#include "space.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <unordered_set>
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
};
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

	const auto gone = std::erase_if(planets, [](const Planet & planet) { return planet.isMarkedForRemoval(); });
	if (gone > 0 && !planets.empty())
		planets.front().forgetAcceleration(); // findAccelerations: the pull of a merged body must not go on
	
	// Option slider/fuel/predictor config values are kept in sync by the
	// Options-menu widget callbacks (see initSetup) and persisted on change.

	for (auto & planet : planets)
		planet.update_planet_sim(timestep, config.heat_enabled, config.fuel_burn_rate);

	killBurntOutStars();
	checkChandrasekharLimit();

	launchColonyShips();
	updateLifeEvents();
	applyBounds();

	flushPlanets();
	total_mass = std::accumulate(planets.begin(), planets.end(), 0.0, [](auto v, const auto & p) {return v + p.getMass(); });

	launchMissiles();
	updateMissiles();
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

		const bool has_ignores = !planets[i].ignore_ids.empty();
		double ax = 0.0;
		double ay = 0.0;
		for (int j = 0; j < n_planets; ++j)
		{
			if (i == j || planets[j].isMarkedForRemoval()) continue;
			if (has_ignores && planets[i].isIgnoring(hot_planets[j].id)) continue;

			// Bodies that already touch merge in this update. Their pull, huge when one is put into
			// the middle of the other, would throw them apart first.
			const Separation to(hot_planets[i], hot_planets[j]);
			if (to.dist < hot_planets[i].radius + hot_planets[j].radius) continue;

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
			double total_heat = 0.0;

			const double mi = hot_planets[i].mass;
			const double ri = hot_planets[i].radius;
			const double ri2 = hot_planets[i].radius_sq;
			const int id_i = hot_planets[i].id;
			const bool can_disintegrate_i = planets[i].canDisintegrate(curr_time);
			const bool has_ignores_i = !planets[i].ignore_ids.empty();
			const bool feels_tides_i = !planets[i].isCompactRemnant();
			const double looseness_i = ri / hot_planets[i].mass_cbrt;
			TidalPull tides;

			for (size_t j = 0; j < n_planets; ++j)
			{
				if (i == static_cast<int>(j) || planets[j].isMarkedForRemoval()) continue;

				if (has_ignores_i) {
					if (planets[i].isIgnoring(hot_planets[j].id)) continue;
				}

				const Separation to(hot_planets[i], hot_planets[j]);
				const double dist = to.dist;
				const double rad_dist = ri + hot_planets[j].radius;

				// Gravity
				if (config.gravity_enabled) {
					const double g_mj = hot_planets[j].g_mass;
					const double factor = to.pull(g_mj);
					ax += factor * to.dx;
					ay += factor * to.dy;

					const double force_mag = g_mj / to.dist2;
					if (force_mag > max_force) {
						max_force = force_mag;
						max_id = hot_planets[j].id;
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
				if (dist < rad_dist)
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
			planets[i].absorbHeat(hot_planets[i].accumulatedHeat * timestep, static_cast<int>(timestep));
		}

		if (planets[i].disintegrationGraceTimeOver(curr_time))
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
			const auto collision_radius = static_cast<float>(pA.getRadius());
			const auto collision_temp = pA.getTemp();

			recordEvent("COLLISION", pA, pB.getId());
			pA.becomeAbsorbedBy(pB);

			addExplosion(collision_pos,
						4 * collision_radius,
						sf::Vector2f(collision_vel.x * 0.5f, collision_vel.y * 0.5f),
						static_cast<int>(sqrt(pB.getMass())));

			const size_t n_particles_to_add = static_cast<size_t>(20 * collision_radius * std::sqrt(collision_radius));
			const size_t n_dust_particles = makeDustRoom(n_particles_to_add);

			for (size_t k = 0; k < n_particles_to_add; k++)
			{
				const auto scatter_pos = collision_pos + random_vector(collision_radius);
				sf::Vector2f rnd_vel = random_vector(30.0);
				rnd_vel *= static_cast<float>(CREATEDUSTSPEEDMULT);
				const auto scatter_vel = collision_vel + rnd_vel;
				const auto lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX);

				double p_temp = collision_temp;
				if (uniform_random(0, 100) < 15) p_temp *= 2.5;

				if (k < n_dust_particles)
					addParticle(scatter_pos, scatter_vel, 2, lifespan, p_temp);
			}
		}
	}
}

// LIFE EVENT TICKER (poll level transitions)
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
		const int maxEver = snapIt == life_snapshots.end() ? 0 : snapIt->second.maxLevel;
		if (cur != prev)
		{
			auto emit = [&](const std::string& text, sf::Color col, bool force = false) {
				auto cd = life_event_cooldown.find(pid);
				if (!force && cd != life_event_cooldown.end() && curr_time - cd->second < 1000.0) return;
				life_event_cooldown[pid] = curr_time;
				life_events.insert(life_events.begin(), LifeEvent{ text, col, 0, pid });
				if (life_events.size() > 12) life_events.pop_back();
			};
			if (cur > prev)
			{
				// Only announce new all-time records: a planet recovering
				// after dying out shouldn't repeat "First life" etc.
				if (cur > maxEver) switch (cur) {
				case 1: emit("First life on " + pname, cGreen); break;
				case 2: emit("Multicellular life on " + pname, cGreen); break;
				case 3: emit("Complex ecosystems on " + pname, cGreen); break;
				case 4: emit("The " + civ + " emerge on " + pname, cCiv); break;
				case 5: emit(civ + " unifies " + pname, cCiv); break;
				case 6: emit(civ + " reaches the stars from " + pname, cCiv); break;
				case 7: emit("Colony of " + civ + " founded on " + pname, cCiv, true); break;
				default: break;
				}
			}
			else
			{
				if (cur == 0)
					emit(prev >= 4 ? "Extinction — " + civ + " falls silent on " + pname : "Life dies out on " + pname,
						prev >= 4 ? cRed : cAmber, prev >= 4);
				else if (prev >= 4 && cur < 4)
					emit(civ + " collapses on " + pname, cRed);
			}
		}
		life_snapshots[pid] = LifeSnapshot{ cur, std::max(maxEver, cur), pname, civ };
	}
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
				life_events.insert(life_events.begin(),
					LifeEvent{ snap.civName + " lost with " + snap.planetName, cRed, 0, -1 });
				if (life_events.size() > 12) life_events.pop_back();
			}
		}
		life_snapshots.erase(pid);
		life_event_cooldown.erase(pid);
	}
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
