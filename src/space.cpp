#include "space.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <unordered_set>
#include "cloud_feeding.h"
#include "diagnostics_ui.h"
#include "particles/particle_container.h"
#include "rng.h"
#include "roche_limit.h"
#include "tidal_shape.h"

namespace {
// The way from one body to another, and the law of gravity along it.
struct Separation
{
	double dx, dy, dist2, dist;

	template <typename Body>
	Separation(const Body& from, const Body& to)
		: dx(static_cast<double>(to.x) - from.x)
		, dy(static_cast<double>(to.y) - from.y)
		, dist2(std::max(dx*dx + dy*dy, 0.01))
		, dist(std::sqrt(dist2))
	{}

	// Times dx and dy: the acceleration towards a body with this G * mass.
	double pull(double g_mass) const { return g_mass / (dist2 * dist); }

	// The same for bodies with these radii. Inside each other the pull falls to nothing in the middle, as inside
	// a real body. Else one that breaks up there, instead of merging, would hurl the other away.
	double pull(double g_mass, double radius_a, double radius_b) const
	{
		if (dist >= radius_a + radius_b) return pull(g_mass);
		const double nearest = std::max(dist, PhysicsUtils::contactDistance(radius_a, radius_b));
		return g_mass / (nearest * nearest * nearest);
	}
};

// Pieces of the same explosion or breakup, and what is left of the star, take no notice of each other at first.
// Always both or neither: a body pulled by one that does not feel it would be driven away by it. Each knows the
// other from the start and forgets all at once, so b still ignores a as long as it ignores any.
bool ignoreEachOther(const Planet& a, const Planet& b)
{
	return b.isIgnoringAny() && a.isIgnoring(b.getId());
}
}

Space::~Space() = default;

Space::Space()
	: particles(std::make_unique<DecimatedLegacyParticleContainer>())
{
	loadOptions();
}

void Space::addExplosion(sf::Vector2f p, double s, sf::Vector2f v, int l)
{
	explosions.push_back({ { p, v, l }, s });
}

void Space::addParticle(sf::Vector2f p,  sf::Vector2f v, double s, double lifespan, double initial_temp, double inner_heat)
{
	particles->add_particle(p, v, s, curr_time+lifespan, initial_temp, false, curr_time, inner_heat);
}

void Space::step(int n, float dt)
{
	const float saved = timestep;
	timestep = dt;
	const sf::Clock clock;
	for (int i = 0; i < n; ++i)
		update();
	if (n > 0)
		update_ms = clock.getElapsedTime().asMicroseconds() / 1000.0 / n;
	timestep = saved;
}

std::string Space::lifeEventsText() const
{
	std::string out;
	for (size_t i = 0; i < life_events.size() && i < 10; ++i) {
		if (!out.empty()) out += " | ";
		out += life_events[i].text;
	}
	return out.empty() ? "(none)" : out;
}

int Space::get_iteration() const
{
	return iteration;
}

void Space::update()
{
	const simrng::StreamScope random(simrng::Stream::Simulation);
	flushPlanets();
	curr_time += timestep;
	updateEffects();

	//SETUP & OTHER
	total_mass = 0;

	if (!planets.empty())
		iteration += 1;

	update_spaceship();

	updateColonyShips();

	particles->update(planets, bound, timestep, curr_time, config.gravity_enabled, config.heat_enabled);

	if (planets.empty()) return;

	prepareHotPlanets();
	findAccelerations();
	firstKickAndDrift();

	std::vector<CollisionEvent> collision_events;
	std::vector<RocheEvent> roche_events;
	computeForcesAndContacts(collision_events, roche_events);
	secondKick();
	applyContacts(collision_events, roche_events);
	applyTides();
	feedClouds();

	const auto gone = std::erase_if(planets, [](const Planet & planet) { return planet.isMarkedForRemoval(); });
	if (gone > 0 && !planets.empty())
		planets.front().forgetAcceleration(); // findAccelerations: the pull of a merged body must not go on
	
	// Option slider/fuel/predictor config values are kept in sync by the
	// Options-menu widget callbacks (see initSetup) and persisted on change.

	updatePlanets();

	killBurntOutStars();
	checkChandrasekharLimit();

	launchColonyShips();
	updateLifeEvents();
	applyBounds();

	flushPlanets();
	updateRareWorlds();
	total_mass = std::accumulate(planets.begin(), planets.end(), 0.0, [](auto v, const auto & p) {return v + p.getMass(); });

	launchMissiles();
	updateMissiles();
}

// Stars burn, and every world lives by its own rules.
void Space::updatePlanets()
{
	updateStarlight();
	const int n_planets = static_cast<int>(planets.size());
	#pragma omp parallel for if(n_planets > 50)
	for (int i = 0; i < n_planets; ++i)
		planets[i].update_planet_sim(timestep, config.heat_enabled, config.fuel_burn_rate, config.life_rate);

	for (auto& planet : planets)
	{
		planet.updatePeople(timestep, config.life_rate); // draws random numbers, so one after the other
		if (planet.getLife().hasCivilization() && planet.getLife().getId() < 0)
			planet.life.giveId(next_people_id++);
	}
}

// Which star shines on a world changes slowly, so only some worlds are looked at in each update.
void Space::updateStarlight()
{
	constexpr int EVERY = 32;	// updates
	for (int i = 0; i < static_cast<int>(planets.size()); ++i)
		if (planets[i].isWorld() && (!planets[i].knowsStarlight() || (i + iteration) % EVERY == 0))
			findStarlight(planets[i]);
}

void Space::findStarlight(Planet& planet) const
{
	constexpr double LEAST = 5.0;	// K of warmth from it, or it is no more than a light in the sky
	double most = LEAST * SBconst / tempConstTwo, light = 0.0;
	for (const auto* bodies : { &planets, &pending_planets })
		for (const Planet& star : *bodies)
		{
			if (star.isWorld() || star.isMarkedForRemoval())
				continue;
			const double heat = star.giveThermalEnergy(1) / std::max(planet.getDist(star), 1.0);
			if (heat > most)
			{
				most = heat;
				light = star.getTemp();
			}
		}
	planet.setStarlight(light);
}

// Prepare Hot Data and Accelerations
void Space::prepareHotPlanets()
{
	const size_t n_planets = planets.size();

	if (hot_planets.size() < n_planets) hot_planets.resize(n_planets);
	if (accelerations.size() < n_planets) accelerations.resize(n_planets);
	tidal_pulls.assign(n_planets, {});

	for (size_t i = 0; i < n_planets; ++i)
	{
		hot_planets[i].x = planets[i].getPosition().x;
		hot_planets[i].y = planets[i].getPosition().y;
		hot_planets[i].mass = planets[i].getMass();
		hot_planets[i].radius = planets[i].getRadius();
		hot_planets[i].radius_sq = hot_planets[i].radius * hot_planets[i].radius;
		hot_planets[i].g_mass = G * hot_planets[i].mass;
		hot_planets[i].id = planets[i].getId();
		hot_planets[i].type = planets[i].getType();
		hot_planets[i].thermalEnergyOutput = (config.heat_enabled && planets[i].emitsHeat()) ? planets[i].giveThermalEnergy(1) : 0.0;
		hot_planets[i].strongestAttractorMag = 0;
		hot_planets[i].strongestAttractorId = -1;
		hot_planets[i].strongestAttractorIdx = -1;
		hot_planets[i].mass_cbrt = static_cast<float>(std::cbrt(hot_planets[i].mass));
		hot_planets[i].accumulatedHeat = 0;
		
		accelerations[i] = planets[i].getAcceleration();
	}
}

// The first kick needs the acceleration at the present positions, normally known from the last update.
// When a body has none yet, all are worked out again: the others do not know its pull either, and
// momentum is only kept when both sides count. The same when a body is gone, else its pull would
// go on for half a step. Same order and same law as in computeForcesAndContacts,
// so a loaded scene goes on exactly as it would have without saving.
void Space::findAccelerations()
{
	if (!config.gravity_enabled ||
		std::all_of(planets.begin(), planets.end(), [](const Planet& planet) { return planet.hasAcceleration() && !planet.isMarkedForRemoval(); }))
		return;

	const int n_planets = static_cast<int>(planets.size());
	#pragma omp parallel for if(n_planets > 50)
	for (int i = 0; i < n_planets; ++i)
	{
		if (planets[i].isMarkedForRemoval()) continue;

		double ax = 0.0;
		double ay = 0.0;
		for (int j = 0; j < n_planets; ++j)
		{
			if (i == j || planets[j].isMarkedForRemoval()) continue;
			if (ignoreEachOther(planets[i], planets[j])) continue;

			// Bodies that already touch merge in this update. Their pull, huge when one is put into
			// the middle of the other, would throw them apart first.
			const Separation to(hot_planets[i], hot_planets[j]);
			if (to.dist < PhysicsUtils::contactDistance(hot_planets[i].radius, hot_planets[j].radius)) continue;

			const double factor = to.pull(hot_planets[j].g_mass);
			ax += factor * to.dx;
			ay += factor * to.dy;
		}
		accelerations[i] = { static_cast<float>(ax), static_cast<float>(ay) };
	}
}

// --- PHASE 1: FIRST KICK + DRIFT ---
void Space::firstKickAndDrift()
{
	const size_t n_planets = planets.size();
	const float half_dt = timestep * 0.5f;
	const float dt = timestep;

	#pragma omp parallel for if(n_planets > 50)
	for (int i = 0; i < static_cast<int>(n_planets); ++i)
	{
		if (planets[i].isMarkedForRemoval()) continue;

		if (config.gravity_enabled)
		{
			sf::Vector2f vel = planets[i].getVelocity();
			vel.x += accelerations[i].x * half_dt;
			vel.y += accelerations[i].y * half_dt;
			planets[i].setVelocity(vel);
		}
		
		sf::Vector2f pos = planets[i].getPosition();
		pos.x += planets[i].getVelocity().x * dt;
		pos.y += planets[i].getVelocity().y * dt;
		planets[i].setPosition(pos);

		hot_planets[i].x = pos.x;
		hot_planets[i].y = pos.y;
	}
}

// --- PHASE 2: BIG UNIFIED PASS (Gravity, Heat, Collisions, Roche) ---
void Space::computeForcesAndContacts(std::vector<CollisionEvent>& collision_events, std::vector<RocheEvent>& roche_events)
{
	const size_t n_planets = planets.size();
	collision_events.reserve(16);
	roche_events.reserve(16);

	#pragma omp parallel if(n_planets > 50)
	{
		#pragma omp for schedule(static)
		for (int i = 0; i < static_cast<int>(n_planets); ++i)
		{
			if (planets[i].isMarkedForRemoval()) continue;

			double ax = 0.0;
			double ay = 0.0;
			double max_force = 0.0;
			int max_id = -1;
			int max_idx = -1;
			double total_heat = 0.0;

			const double mi = hot_planets[i].mass;
			const double ri = hot_planets[i].radius;
			const double ri2 = hot_planets[i].radius_sq;
			const int id_i = hot_planets[i].id;
			const bool can_disintegrate_i = planets[i].canDisintegrate(curr_time);
			const bool has_ignores_i = planets[i].isIgnoringAny();	// most have none: saves a call for each pair
			const bool feels_tides_i = config.gravity_enabled && !planets[i].isCompactRemnant();
			const double looseness_i = ri / hot_planets[i].mass_cbrt;
			TidalPull tides;

			for (size_t j = 0; j < n_planets; ++j)
			{
				if (i == static_cast<int>(j) || planets[j].isMarkedForRemoval()) continue;

				if (has_ignores_i && ignoreEachOther(planets[i], planets[j])) continue;

				const Separation to(hot_planets[i], hot_planets[j]);
				const double dist = to.dist;
				const double rad_dist = ri + hot_planets[j].radius;

				// Gravity
				if (config.gravity_enabled) {
					const double g_mj = hot_planets[j].g_mass;
					const double factor = to.pull(g_mj, ri, hot_planets[j].radius);
					ax += factor * to.dx;
					ay += factor * to.dy;

					const double force_mag = g_mj / to.dist2;
					if (force_mag > max_force) {
						max_force = force_mag;
						max_id = hot_planets[j].id;
						max_idx = static_cast<int>(j);
					}
				}

				// Heat
				if (config.heat_enabled && hot_planets[j].thermalEnergyOutput > 0) {
					const auto heat = tempConstTwo * ri2 * hot_planets[j].thermalEnergyOutput / std::max(dist, 1.0);
					total_heat += heat;
				}

				// Tides: stretching, shedding and breakup
				if (feels_tides_i)
				{
					const BodyType type_j = hot_planets[j].type;
					const auto zones = RocheLimit::zones(looseness_i, hot_planets[j].mass_cbrt, rad_dist,
						type_j == NEUTRONSTAR && planets[j].isMagnetar());
					if (dist < zones.stretching && RocheLimit::canDisrupt(mi, hot_planets[j].mass,
						type_j == BLACKHOLE || type_j == NEUTRONSTAR || type_j == WHITEDWARF))
					{
						if (dist < zones.breakup && can_disintegrate_i)
						{
							#pragma omp critical(events)
							roche_events.push_back({i, static_cast<int>(j)});
							break;
						}
						const double stretch = zones.stretch(dist);
						if (stretch > tides.stretch)
							tides = { static_cast<int>(j), stretch, can_disintegrate_i ? zones.sheddingDepth(dist) : 0.0, can_disintegrate_i };
					}
				}

				// Collision
				if (dist < rad_dist && PhysicsUtils::collide(to.dx, to.dy, planets[j].getVelocity() - planets[i].getVelocity(), ri, hot_planets[j].radius, timestep))
				{
					// Compact remnants always absorb less dense objects
					auto compactness = [](BodyType t) {
						if (t == BLACKHOLE)    return 3;
						if (t == NEUTRONSTAR)  return 2;
						if (t == WHITEDWARF)   return 1;
						return 0;
					};
					const int ci = compactness(hot_planets[i].type);
					const int cj = compactness(hot_planets[j].type);

					if (ci < cj || (ci == cj && mi <= hot_planets[j].mass))
					{
						#pragma omp critical(events)
						collision_events.push_back({i, static_cast<int>(j)});
						break; // Planet i is absorbed
					}
				}
			}

			accelerations[i].x = static_cast<float>(ax);
			accelerations[i].y = static_cast<float>(ay);
			hot_planets[i].strongestAttractorMag = max_force;
			hot_planets[i].strongestAttractorId = max_id;
			hot_planets[i].strongestAttractorIdx = max_idx;
			hot_planets[i].accumulatedHeat = total_heat;
			tidal_pulls[i] = tides;
		}
	}
}

// --- PHASE 3: SECOND KICK + SYNC ---
void Space::secondKick()
{
	const size_t n_planets = planets.size();
	const float half_dt = timestep * 0.5f;

	#pragma omp parallel for if(n_planets > 50)
	for (int i = 0; i < static_cast<int>(n_planets); ++i)
	{
		if (planets[i].isMarkedForRemoval()) continue;
		
		if (config.gravity_enabled) {
			sf::Vector2f vel = planets[i].getVelocity();
			vel.x += accelerations[i].x * half_dt;
			vel.y += accelerations[i].y * half_dt;
			planets[i].setVelocity(vel);
			planets[i].setAcceleration(accelerations[i]);
		}
		else
			planets[i].forgetAcceleration(); // for when gravity is switched on again

		planets[i].setStrongestAttractorStrength(hot_planets[i].strongestAttractorMag);
		planets[i].setStrongestAttractorIdRef(hot_planets[i].strongestAttractorId);
		
		if (config.heat_enabled) {
			planets[i].setWarmth(hot_planets[i].accumulatedHeat / (SBconst * hot_planets[i].radius_sq));
			planets[i].absorbHeat(hot_planets[i].accumulatedHeat * timestep, static_cast<int>(timestep));
		}

		// What is left of a star goes on ignoring each piece until the piece no longer ignores it (ignoreEachOther).
		if (planets[i].disintegrationGraceTimeOver(curr_time) && !planets[i].isCompactRemnant())
			planets[i].clearIgnores();
	}
}

// --- PHASE 4: PROCESS EVENTS (Serial) ---
void Space::applyContacts(std::vector<CollisionEvent>& collision_events, std::vector<RocheEvent>& roche_events)
{
	// The threads above add events in whatever order they finish. Handling them in
	// body order keeps runs repeatable: each event draws random numbers for its debris.
	std::sort(roche_events.begin(), roche_events.end(),
		[](const RocheEvent& a, const RocheEvent& b) { return a.planet_idx < b.planet_idx; });
	std::sort(collision_events.begin(), collision_events.end(),
		[](const CollisionEvent& a, const CollisionEvent& b) { return a.planetA_idx < b.planetA_idx; });

	for (const auto& ev : roche_events) {
		if (ev.planet_idx < (int)planets.size() && !planets[ev.planet_idx].isMarkedForRemoval()) {
			disintegratePlanet(planets[ev.planet_idx], &planets[ev.heavy_idx]);
		}
	}

	absorbCollidedPlanets(collision_events);
}

// Being stretched heats a body, so that it glows before it sheds and is as hot as its pieces
// when it breaks up. The energy is not taken from the orbit. Bodies too light to be torn stay cold.
void Space::heatByTides(Planet& victim, double stretch) const
{
	double target = RocheLimit::TIDAL_TEMP * stretch / RocheLimit::MAX_STRETCH;
	if (victim.isMainSequenceStar())
	{
		const double own = victim.fusionEnergy() / (SBconst * victim.getRadius() * victim.getRadius());
		target = std::min(target, RocheLimit::MAX_STAR_HEATING * own);
	}
	if (victim.getTemp() < target)
		victim.setTemp(RocheLimit::heatedTemp(victim.getTemp(), target, timestep));
}

// Stretched bodies are heated, and lose their outer layers in the shedding zone. Dust has no mass, so all of the
// lost mass goes to the heavy body at once: mass and momentum are kept, and the stream
// is only what it looks like.
void Space::applyTides()
{
	for (size_t i = 0; i < tidal_pulls.size(); ++i)
	{
		Planet& victim = planets[i];
		const TidalPull& tides = tidal_pulls[i];
		if (tides.heavy_idx < 0)
		{
			victim.followTide(0.0, { 0, 0 }, 0.0, timestep);
			victim.settle(timestep);
			victim.setSheddingTo(-1);
			continue;
		}

		Planet& heavy = planets[tides.heavy_idx];
		victim.followTide(tides.stretch, heavy.getPosition() - victim.getPosition(), turnRate(victim, heavy), timestep);
		if (victim.isMarkedForRemoval() || heavy.isMarkedForRemoval())
			continue;

		if (tides.heats && config.heat_enabled)
			heatByTides(victim, tides.stretch);

		const double lost = RocheLimit::shedMass(victim.getMass(), tides.shedding_depth, timestep);
		if (lost <= 0.0)
		{
			victim.settle(timestep);
			continue;
		}

		if (victim.getSheddingTo() != heavy.getId())
		{
			recordEvent("SHEDDING", victim, heavy.getId());
			victim.setSheddingTo(heavy.getId());
		}
		addStream(victim, heavy, lost / victim.getMass());

		const bool was_star = victim.isMainSequenceStar();
		const Planet before(victim);
		victim.splitOff(lost).becomeAbsorbedBy(heavy);
		if (was_star && !victim.isMainSequenceStar())
			fadeStarshine(before); // the light must not vanish in one frame
	}
}

// Gas clouds become part of the body that pulls hardest on them (CloudFeeding): of worlds, giants, stars, remnants
// and heavier clouds, not of asteroids. No collision: nothing is seen or told of it. One after the other, so that
// the result does not depend on the number of threads.
void Space::feedClouds()
{
	for (size_t i = 0; i < planets.size(); ++i)
	{
		Planet& cloud = planets[i];
		const int j = hot_planets[i].strongestAttractorIdx; // -1 without gravity
		if (j < 0 || cloud.isMarkedForRemoval() || !cloud.isCloud())
			continue;
		Planet& body = planets[j];
		if (body.isMarkedForRemoval())
			continue;
		// Of two equal clouds the first one grows.
		const bool heavier = body.getMass() > cloud.getMass() || (body.getMass() == cloud.getMass() && j < static_cast<int>(i));
		if (body.isCloud() ? !heavier : body.getMass() < ASTEROID_LIMIT && !body.isCompactRemnant())
			continue;

		const double left = CloudFeeding::massLeft(cloud.getMass(), cloud.getDist(body) / body.getRadius(), timestep);
		if (left >= cloud.getMass())
			continue;
		Planet part = cloud.splitEvenly(cloud.getMass() - left);

		// The next step starts with the pulls of this update. That of the two on each other has to fit their new
		// masses, or momentum is lost.
		const Separation to(hot_planets[i], hot_planets[j]);
		const double change = to.pull(G * part.getMass(), hot_planets[i].radius, hot_planets[j].radius);
		const sf::Vector2f pull(static_cast<float>(change * to.dx), static_cast<float>(change * to.dy));
		cloud.setAcceleration(cloud.getAcceleration() + pull);
		body.setAcceleration(body.getAcceleration() + pull);

		const double heat = part.thermalEnergy(); // all of it goes along; a collision passes on only a part
		part.setThermalEnergy(0.0);
		part.becomeAbsorbedBy(body);
		body.increaseThermalEnergy(heat);
		if (left <= 0.0)
			cloud.markForRemoval();
	}
}

// Dust flows out of the two tips of the stretched victim, most of it towards the heavy
// body, and narrows into a stream; gravity does the rest. It starts inside the body and
// with its temperature, so that no seam shows.
void Space::addStream(const Planet& victim, const Planet& heavy, double lost_part)
{
	const double radius = victim.getRadius();
	const double expected = STREAM_DUST * std::sqrt(radius) * lost_part;
	const auto wanted = static_cast<size_t>(expected + uniform_random(0.0, 1.0));
	if (wanted == 0)
		return;
	const size_t count = makeDustRoom(wanted, STREAM_DUST_SHARE);

	const TidalShape shape(victim, heavy);
	const double inner_heat = victim.hasStellarInterior() ? INNER_HEAT * std::min(victim.getTidalStretch() / RocheLimit::MAX_STRETCH, 1.0) : 0.0;
	for (size_t i = 0; i < wanted; ++i)
	{
		const double direction = uniform_random(0.0, 1.0) < STREAM_FAR_SIDE ? -1.0 : 1.0;
		const double start = uniform_random(0.75, 0.95) * shape.length;
		const double half_width = shape.width * std::sqrt(1.0 - start * start / (shape.length * shape.length));
		const double across = uniform_random(-0.8, 0.8) * half_width;
		const double narrowing = shape.narrowing(across, start);
		// As if it left at some moment during this step, for an even flow with large steps.
		const double moved = uniform_random(0.0, 1.0) * timestep;

		const double out = direction * (start * radius + shape.speed * moved);
		const double off = across * radius + narrowing * moved;
		const auto offset = static_cast<float>(out) * shape.inward + static_cast<float>(off) * shape.side;
		const auto velocity = victim.getVelocity() + shape.turning(offset) + static_cast<float>(direction * shape.speed) * shape.inward + static_cast<float>(narrowing) * shape.side;
		const double temp = victim.getTemp() * uniform_random(0.9, 1.1);
		const double lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX);
		if (i < count)
			addParticle(victim.getPosition() + offset, velocity, 2, lifespan, temp, inner_heat);
	}
}

// What an impact throws up: a fan away from the surface, more for a harder hit. Slow pieces fall back, the
// fastest escape. It moves along with the world. place: of the fallen body, impact: its velocity, both compared
// with the world before they became one. Has its own random numbers, so that it changes nothing for the bodies.
void Space::addEjecta(const Planet& fallen, const Planet& world, sf::Vector2f place, sf::Vector2f impact)
{
	const simrng::StreamScope random(simrng::Stream::Ejecta);
	const double impact_speed = std::hypot(impact.x, impact.y);
	const double energy = 0.5 * fallen.getMass() * impact_speed * impact_speed;
	const size_t count = makeDustRoom(static_cast<size_t>(std::min(EJECTA_DUST * energy, EJECTA_DUST_MAX)), STREAM_DUST_SHARE);

	const double radius = world.getRadius();
	const double escape_speed = std::sqrt(2.0 * G * world.getMass() / radius);
	const double top_speed = std::min(0.6 * (escape_speed + impact_speed), 2.0 * escape_speed);
	const double middle = std::atan2(place.y, place.x);
	const double half_width = std::asin(std::min(fallen.getImpactRadius() / radius, 1.0));
	const double grazing = impact_speed > 0.0 ? (place.x * impact.y - place.y * impact.x) / (std::hypot(place.x, place.y) * impact_speed) : 0.0; // -1 to 1, 0 is straight down
	const double size = std::clamp(0.3 * fallen.getImpactRadius(), 0.3, 1.4);
	const sf::Vector2f contact = world.getPosition() + static_cast<float>(radius / std::hypot(place.x, place.y)) * place;
	addExplosion(contact, 4.0 * fallen.getImpactRadius(), world.getVelocity(), std::max(EJECTA_FLASH_TIME, static_cast<int>(std::sqrt(world.getMass()))));
	const double icy = fallen.getTemp() < 273.0 ? fallen.getComposition().body[Composition::WATER] : 0.0;

	for (size_t i = 0; i < count; ++i)
	{
		const double side = uniform_random(-0.5, 0.5) + uniform_random(-0.5, 0.5); // -1 to 1, most in the middle
		const double at = middle + side * half_width;
		const double towards = at + side * std::max(EJECTA_FAN - half_width, 0.0) + 0.4 * grazing;
		const double speed = top_speed * uniform_random(0.05, 1.0) * (1.0 - 0.35 * side * side);
		const sf::Vector2f up(static_cast<float>(std::cos(at)), static_cast<float>(std::sin(at)));
		const sf::Vector2f velocity(static_cast<float>(speed * std::cos(towards)), static_cast<float>(speed * std::sin(towards)));
		// As if it left at some moment during this step, for an even flow with large steps.
		const auto offset = static_cast<float>(radius + size) * up + static_cast<float>(uniform_random(0.0, timestep)) * velocity;
		// Hottest in the middle of the fan, darker to its edges, where the ice is.
		const double edge = std::abs(side);
		const bool ice = uniform_random(0.0, 1.0) < icy * edge;
		const double temp = ice ? fallen.getTemp() : std::max(fallen.getTemp(), EJECTA_TEMP * uniform_random(0.6, 1.0) * std::pow(1.0 - edge, 1.5));
		const double coarse = uniform_random(0.0, 1.0); // few are large
		particles->add_particle(world.getPosition() + offset, world.getVelocity() + velocity, size * (0.4 + 0.6 * coarse * coarse * coarse) * (ice ? 0.5 : 1.0),
			curr_time + 0.25 * uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX), temp, ice, curr_time);
	}
}

void Space::absorbCollidedPlanets(const std::vector<CollisionEvent>& collision_events)
{
	// Resolve collision chains: if A->B and B->C, then A should be absorbed by C
	std::map<int, int> absorbed_by;
	for (const auto& ev : collision_events) {
		absorbed_by[ev.planetA_idx] = ev.planetB_idx;
	}

	// Break cycles: if A->B and B->A, keep the lower index as absorber
	for (auto it = absorbed_by.begin(); it != absorbed_by.end(); ) {
		int a = it->first;
		int b = it->second;
		if (absorbed_by.count(b) && absorbed_by[b] == a) {
			// Mutual absorption — break cycle by removing the higher index from the map
			if (a > b)
				it = absorbed_by.erase(it);
			else {
				absorbed_by.erase(b);
				++it;
			}
		} else {
			++it;
		}
	}

	auto find_ultimate_absorber = [&](int idx) -> int {
		int steps = 0;
		while (absorbed_by.count(idx) && steps++ < 100)
			idx = absorbed_by[idx];
		return idx;
	};

	// Group by ultimate absorber to process all at once
	std::map<int, std::vector<int>> absorption_groups;
	for (const auto& [absorbed_idx, _] : absorbed_by) {
		int ultimate = find_ultimate_absorber(absorbed_idx);
		absorption_groups[ultimate].push_back(absorbed_idx);
	}

	for (const auto& [absorber_idx, absorbed_list] : absorption_groups) {
		if (absorber_idx >= (int)planets.size() || planets[absorber_idx].isMarkedForRemoval())
			continue;

		for (int absorbed_idx : absorbed_list) {
			if (absorbed_idx >= (int)planets.size() || planets[absorbed_idx].isMarkedForRemoval())
				continue;

			Planet& pA = planets[absorbed_idx];
			Planet& pB = planets[absorber_idx];

			const auto collision_pos = pA.getPosition();
			const auto collision_vel = pA.getVelocity();
			const auto collision_radius = static_cast<float>(pA.getImpactRadius());
			const auto collision_temp = pA.getTemp();
			const auto between = collision_pos - pB.getPosition();
			const auto place = std::hypot(between.x, between.y) > 0.001f ? between : sf::Vector2f(0.0f, -1.0f); // one on top of the other
			const auto impact = collision_vel - pB.getVelocity();
			const bool throws_up = pB.isWorld(); // stars and remnants swallow it

			// The smaller ball of rock that stands in for a cloud touches further in; 0 for all other bodies.
			const float shift = std::min(static_cast<float>(pA.getRadius() - pA.getImpactRadius()), std::hypot(place.x, place.y));
			const auto hit_pos = collision_pos - (shift / std::hypot(place.x, place.y)) * place;

			recordEvent("COLLISION", pA, pB.getId());
			if (pA.becomeAbsorbedBy(pB))
			{
				recordEvent("LIFE_BROUGHT", pB, pA.getId());
				if (!pB.isPiece() && pB.getMass() >= ASTEROID_LIMIT) // the pieces of a broken world fall on each other all the time
					life_brought[pB.getId()] = pA.getMass() < ASTEROID_LIMIT ? "An asteroid brought life to " + pB.getName()
						: "Life came to " + pB.getName() + " with " + pA.getName();
			}

			if (!throws_up)
				addExplosion(hit_pos,
							4 * collision_radius,
							sf::Vector2f(collision_vel.x * 0.5f, collision_vel.y * 0.5f),
							static_cast<int>(sqrt(pB.getMass())));

			const size_t n_particles_to_add = static_cast<size_t>(20 * collision_radius * std::sqrt(collision_radius));
			const size_t n_dust_particles = makeDustRoom(n_particles_to_add);

			for (size_t k = 0; k < n_particles_to_add; k++)
			{
				const auto scatter_pos = hit_pos + random_vector(collision_radius);
				sf::Vector2f rnd_vel = random_vector(30.0);
				rnd_vel *= static_cast<float>(CREATEDUSTSPEEDMULT);
				const auto scatter_vel = collision_vel + rnd_vel;
				const auto lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX);

				double p_temp = collision_temp;
				if (uniform_random(0, 100) < 15) p_temp *= 2.5;

				const auto from_world = scatter_pos - pB.getPosition();
				const bool inside = throws_up && std::hypot(from_world.x, from_world.y) < pB.getRadius();
				if (k < n_dust_particles && !inside)
					addParticle(scatter_pos, scatter_vel, 2, lifespan, p_temp);
			}
			if (throws_up)
				addEjecta(pA, pB, place, impact);
		}
	}
}

// LIFE EVENT TICKER (poll level transitions)
// A new line in the ticker, the newest first. A click on it opens this body, -1 for none.
void Space::announce(const std::string& text, sf::Color color, int id)
{
	life_events.insert(life_events.begin(), LifeEvent{ text, color, 0, id });
	if (life_events.size() > 12) life_events.pop_back();
}

void Space::updateLifeEvents()
{
	const sf::Color cGreen(120, 255, 140), cCiv(120, 220, 255), cRed(255, 110, 110), cAmber(255, 200, 110);
	std::unordered_set<int> seen;
	seen.reserve(planets.size());
	for (auto& planet : planets)
	{
		const int pid = planet.getId();
		seen.insert(pid);
		const int cur = static_cast<int>(planet.getLife().getTypeEnum());
		auto snapIt = life_snapshots.find(pid);
		const int prev = snapIt == life_snapshots.end() ? 0 : snapIt->second.level;
		const std::string pname = planet.getName();
		const std::string civ = planet.getLife().getCivName();
		int maxEver = snapIt == life_snapshots.end() ? 0 : snapIt->second.maxLevel;
		if (cur < INTELLIGENT_TRIBAL)
			maxEver = std::min(maxEver, static_cast<int>(MULTICELL_COMPLEX)); // the next people will be news
		const auto brought = life_brought.find(pid);
		// Also when a world shrinks to an asteroid: its life is dormant, not dead
		const bool silent = (planet.isPiece() || planet.getMass() < ASTEROID_LIMIT) && std::max(cur, prev) < INTELLIGENT_TRIBAL && brought == life_brought.end();
		if (cur != prev && !silent)
		{
			auto emit = [&](const std::string& text, sf::Color col, bool force = false) {
				auto cd = life_event_cooldown.find(pid);
				if (!force && cd != life_event_cooldown.end() && curr_time - cd->second < 1000.0) return;
				life_event_cooldown[pid] = curr_time;
				announce(text, col, pid);
			};
			if (cur > prev)
			{
				// Only announce new all-time records: a planet recovering
				// after dying out shouldn't repeat "First life" etc.
				if (brought != life_brought.end()) emit(brought->second, cGreen, true);
				else if (cur > maxEver) switch (cur) {
				case 1: emit("First life on " + pname, cGreen); break;
				case 2: emit("Multicellular life on " + pname, cGreen); break;
				case 3: emit("Complex ecosystems on " + pname, cGreen); break;
				case 4: emit("The " + civ + " emerge on " + pname, cCiv); break;
				case 5: emit("The " + civ + " unify " + pname, cCiv); break;
				case 6: emit("The " + civ + " reach the stars from " + pname, cCiv); break;
				case 7: emit("Colony of the " + civ + " founded on " + pname, cCiv, true); break;
				default: break;
				}
			}
			else
			{
				if (cur == 0)
					emit(prev >= 4 ? "Extinction — the " + snapIt->second.civName + " fall silent on " + pname : "Life dies out on " + pname,
						prev >= 4 ? cRed : cAmber, prev >= 4);
				else if (prev >= 4 && cur < 4)
					emit("The " + snapIt->second.civName + " collapse on " + pname, cRed);
			}
		}
		life_snapshots[pid] = LifeSnapshot{ cur, std::max(maxEver, cur), pname, civ };
	}
	life_brought.clear();
	std::vector<int> vanished;
	for (const auto& kv : life_snapshots)
		if (!seen.count(kv.first)) vanished.push_back(kv.first);
	for (int pid : vanished)
	{
		const auto snap = life_snapshots[pid];
		if (snap.level >= 4)
		{
			auto cd = life_event_cooldown.find(pid);
			if (cd == life_event_cooldown.end() || curr_time - cd->second >= 1000.0)
			{
				life_event_cooldown[pid] = curr_time;
				announce("The " + snap.civName + " are lost with " + snap.planetName, cRed, -1);
			}
		}
		life_snapshots.erase(pid);
		life_event_cooldown.erase(pid);
	}
}

void Space::updateRareWorlds()
{
	std::map<int, RareWorld> now;
	for (const Planet& planet : planets)
		if (isSuperRare(planet.getWorldClass()))
			now[planet.getId()] = { planet.getWorldClass(), planet.getMass() };

	const auto record = [this](const char* kind, int id, const RareWorld& world) {
		addSimEvent({ iteration, curr_time, kind, id, className(world.worldClass), world.mass, -1 });
	};
	for (const auto& [id, world] : rare_worlds)
		if (!now.contains(id))
			record("RARE_LOST", id, world);
	for (const auto& [id, world] : now)
		if (!rare_worlds.contains(id))
			record("RARE_WORLD", id, world);
	rare_worlds = std::move(now);
}

void Space::applyBounds()
{
	//CHECKING IF ANYTHING IS OUTSIDE BOUNDS
	if (bound.isActive())
	{
		//PLANETS
		for (auto& planet : planets)
		{
			if (bound.isOutside(sf::Vector2f(planet.getPosition().x, planet.getPosition().y)))
				removePlanet(planet.getId());
		}
		
		//SHIP
		if (bound.isOutside(ship.getpos())) ship.destroy();
	}

	//PLACING BOUND AROUND MASS CENTRE IF AUTOBOUND IS ENABLED
	if (autoBound->isChecked() && iteration%BOUND_AUTO_UPDATE_RATE == 0)
	{
		bound.setPos(centerOfMassAll());
		bound.setActiveState(true);
		bound.setRad(config.autobound_size);
	}
}

void Space::launchMissiles()
{
	// MISSILE LOGIC
	if (ship.isExist())
	{
		for (auto& planet : planets)
		{
			if (planet.getLife().getTypeEnum() >= 6)
			{
				if (uniform_random(0, MISSILE_LAUNCH_COOLDOWN) == 0)
				{
					double dist = std::hypot(planet.getx() - ship.getpos().x, planet.gety() - ship.getpos().y);
					if (dist < MISSILE_DETECTION_RANGE)
					{
						Missile m;
						double angle = atan2(ship.getpos().y - planet.gety(), ship.getpos().x - planet.getx());
						// Spawn at surface
						m.pos = sf::Vector2f(planet.getx() + cos(angle) * (planet.getRadius() + 2),
											 planet.gety() + sin(angle) * (planet.getRadius() + 2));

						m.current_speed = MISSILE_START_SPEED;
						m.vel = sf::Vector2f(static_cast<float>(cos(angle)) * static_cast<float>(m.current_speed), static_cast<float>(sin(angle)) * static_cast<float>(m.current_speed));
						m.life = MISSILE_LIFESPAN;
						m.owner_id = planet.getLife().getId();
						m.color = planet.getLife().getCol();
						missiles.push_back(m);
					}
				}
			}
		}
	}
}

void Space::updateMissiles()
{
	for (auto it = missiles.begin(); it != missiles.end(); )
	{
		bool destroyed = false;
		it->life -= static_cast<int>(timestep);
		if (it->life <= 0)
		{
			destroyed = true;
			addExplosion(it->pos, 10, it->vel, 15);
		}

		if (!destroyed)
		{
			// Accelerate
			it->current_speed += MISSILE_ACCELERATION * timestep;
			if (it->current_speed > MISSILE_MAX_SPEED) it->current_speed = MISSILE_MAX_SPEED;

			// Guidance
			if (ship.isExist())
			{
				double target_angle = atan2(ship.getpos().y - it->pos.y, ship.getpos().x - it->pos.x);
				double current_angle = atan2(it->vel.y, it->vel.x);
				double diff = target_angle - current_angle;
				while (diff > PI) diff -= 2 * PI;
				while (diff < -PI) diff += 2 * PI;

				double turn = std::clamp(diff, -MISSILE_TURN_SPEED * timestep, MISSILE_TURN_SPEED * timestep);
				double new_angle = current_angle + turn;
				it->vel = sf::Vector2f(static_cast<float>(cos(new_angle)) * static_cast<float>(it->current_speed), static_cast<float>(sin(new_angle)) * static_cast<float>(it->current_speed));
			}
			else
			{
				// Maintain velocity if ship is gone
				double current_angle = atan2(it->vel.y, it->vel.x);
				it->vel = sf::Vector2f(static_cast<float>(cos(current_angle)) * static_cast<float>(it->current_speed), static_cast<float>(sin(current_angle)) * static_cast<float>(it->current_speed));
			}

			it->pos += it->vel * static_cast<float>(timestep);

			// Collision with planets
			for (auto& planet : planets)
			{
				double dx = static_cast<double>(planet.getx()) - it->pos.x;
				double dy = static_cast<double>(planet.gety()) - it->pos.y;
				if (dx * dx + dy * dy < planet.getRadius() * planet.getRadius())
				{
					destroyed = true;
					addExplosion(it->pos, 15, planet.getVelocity(), 20);
					
					// Heat up the planet (arbitrary but significant energy)
					planet.increaseThermalEnergy(COLLISION_HEAT_MULTIPLIER * 0.1); 
					break;
				}
			}

			// Collision with ship
			if (!destroyed && ship.isExist())
			{
				double dx = static_cast<double>(ship.getpos().x) - it->pos.x;
				double dy = static_cast<double>(ship.getpos().y) - it->pos.y;
				if (dx * dx + dy * dy < 15 * 15) // Rough ship hitbox
				{
					destroyed = true;
					ship.missileHit(*this);
					addExplosion(it->pos, 10, ship.getvel(), 15);
				}
			}

			// Collision with projectiles
			if (!destroyed)
			{
				for (auto const& proj : ship.projectiles)
				{
					double dx = static_cast<double>(proj.pos.x) - it->pos.x;
					double dy = static_cast<double>(proj.pos.y) - it->pos.y;
					if (dx * dx + dy * dy < 10 * 10)
					{
						destroyed = true;
						addExplosion(it->pos, 8, { 0,0 }, 12);
						break;
					}
				}
			}
		}

		if (destroyed) it = missiles.erase(it);
		else ++it;
	}
}

bool Space::auto_bound_active() const
{
	return config.autobound;
}

void Space::update_spaceship()
{
	int mode = ship.move(timestep);
	if (mode == 1)
	{
        // ... (Smoke generation logic handled in move or here?) 
        // Wait, move() returns mode but doesn't spawn smoke. 
        // The original code spawned smoke here based on mode.
        // I need to keep the smoke spawning but update it to match new ship if needed.
        // For now, just removing the isLanded check.
        
		sf::Vector2f v;
		double angl = static_cast<double>(uniform_random(-50, 50)) / 150 + 2 * PI*ship.getAngle() / 360;

		sf::Vector2f p;
		p.x = ship.getpos().x - 7 * cos(angl); // Adjusted for new ship length
		p.y = ship.getpos().y - 7 * sin(angl);

		v.x = ship.getvel().x - cos(angl)*SHIP_GAS_EJECT_SPEED;
		v.y = ship.getvel().y - sin(angl)*SHIP_GAS_EJECT_SPEED;
		addParticle(p, v, uniform_random(1.3, 1.5), uniform_random(300.0, 500.0));

        // Extra smoke
		angl = static_cast<double>(uniform_random(-50, 50)) / 150 + 2 * PI*ship.getAngle() / 360;
		v.x = ship.getvel().x - cos(angl)*SHIP_GAS_EJECT_SPEED;
		v.y = ship.getvel().y - sin(angl)*SHIP_GAS_EJECT_SPEED;
		addParticle(p, v, uniform_random(1.3, 1.5), uniform_random(150.0, 250.0));
	}
	else if (mode == -1)
	{
        // Reverse thrust smoke
		sf::Vector2f v;
		double angl = static_cast<double>(uniform_random(-50, 50)) / 150 + 2 * PI*ship.getAngle() / 360;

		sf::Vector2f p;
		p.x = ship.getpos().x + 5 * cos(angl);
		p.y = ship.getpos().y + 5 * sin(angl);

		v.x = ship.getvel().x + cos(angl)*SHIP_GAS_EJECT_SPEED;
		v.y = ship.getvel().y + sin(angl)*SHIP_GAS_EJECT_SPEED;
		addParticle(p, v, uniform_random(1.3, 1.5), uniform_random(300.0, 500.0));
	}

	for (const auto & planet : planets)
	{
		if (ship.isExist() && !ship.pullofGravity(planet, ship, timestep, config.gravity_enabled))
			addExplosion(ship.getpos(), 10, sf::Vector2f(0, 0), 10);
	}

    if (ship.isExist())
    {
        ship.handleInput(*this, timestep);

        ship.updateProjectiles(timestep, *this);
        ship.checkProjectileCollisions(*this, timestep);
        ship.updateGrapple(timestep, *this);
        ship.updateTug(*this, timestep);
        ship.checkShield(*this, timestep);
        ship.updateTrajectory(*this);
    }
}

template<typename T>
T generate_uniform(T min, T max) {
	if constexpr (std::is_integral_v<T>) {
		std::uniform_int_distribution<T> uniform(min, max);
		return uniform(simrng::engine());
	}
	else if constexpr (std::is_floating_point_v<T>) {
		std::uniform_real_distribution<T> uniform(min, max);
		return uniform(simrng::engine());
	}
}

int Space::uniform_random(int min, int max)
{
	return generate_uniform<int>(min, max);
}

double Space::uniform_random(double min, double max)
{
	return generate_uniform<double>(min, max);
}

sf::Vector2f Space::random_vector(double magn)
{
	const auto angle = generate_uniform<double>(0.0, 2.0*PI);
	const auto magnitude = generate_uniform<double>(0.0, magn);
	return sf::Vector2f
	{
		static_cast<float>(cos(angle) * magnitude),
		static_cast<float>(sin(angle) * magnitude)
	};
}

double Space::placeTemperature(sf::Vector2f pos, int exceptId) const
{
	double energy = 0;
	for (const auto* bodies : { &planets, &pending_planets })
		for (const Planet& planet : *bodies)
			if (planet.emitsHeat() && planet.getId() != exceptId)
			{
				const sf::Vector2f way = planet.getPosition() - pos;
				energy += planet.giveThermalEnergy(1) / std::max(std::hypot(way.x, way.y), 1.0f);
			}
	return energy * tempConstTwo / SBconst;
}

double Space::thermalEnergyAtPosition(sf::Vector2f pos)
{
	if (!config.heat_enabled) return 0.0;

	double tEnergyFromOutside = 0;

	for (const auto& planet : planets)
	{
		if (planet.emitsHeat())
		{
			double dist = sqrt((planet.getPosition().x - pos.x)*(planet.getPosition().x - pos.x) + (planet.getPosition().y - pos.y) * (planet.getPosition().y - pos.y));
			tEnergyFromOutside += planet.giveThermalEnergy(1)/ std::max(dist, 1.0);
		}
	}

	return tEnergyFromOutside;
}
