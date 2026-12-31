// The life of bodies: adding, finding, removing, breaking up, exploding, stellar deaths and reset.
#include "space.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include "rng.h"
#include "roche_limit.h"
#include "tidal_shape.h"

namespace {
StellarSubType rollNeutronStarSubType()
{
	std::uniform_real_distribution<double> dist(0.0, 1.0);
	double roll = dist(simrng::engine());
	if (roll < 0.20) return MAGNETAR;     // 20%
	if (roll < 0.55) return PULSAR;       // 35%
	return SUBTYPE_NONE;                  // 45%
}
}

int Space::addPlanet(Planet&& p)
{
	giveId(p);
	const auto id = p.getId();

	const simrng::StreamScope random(simrng::Stream::Composition);
	const double place = placeTemperature(p.getPosition(), id);
	if (!p.getComposition().known())
		p.setComposition(chooseComposition(p.getType(), p.getMass(), place, simrng::engine()));
	if (p.isWorld())
	{
		PlanetState planet = p.getPlanet();
		if (planet.core <= 0.0)
			planet.core = chooseCore(planet.made, planet.mass, place, simrng::engine());
		p.setWarmth(place);
		findStarlight(p);
		p.setPlanet(planet);
	}

	const bool shines = !p.isWorld();
	pending_planets.push_back(std::move(p));
	if (shines) // what is there already sees the new star at once, also while paused
		for (auto* bodies : { &planets, &pending_planets })
			for (Planet& planet : *bodies)
				if (planet.isWorld() && planet.getStarlight() <= 0.0)
				{
					planet.setWarmth(placeTemperature(planet.getPosition(), planet.getId()));
					findStarlight(planet);
					planet.updateDerived();
				}
	return id;
}

void Space::flushPlanets()
{
	if (pending_planets.empty())
		return;

	for (auto& p : pending_planets)
		planets.push_back(std::move(p));

	pending_planets.clear();
}

sf::Vector3f Space::centerOfMass(const std::vector<int> & object_ids)
{
	auto tMass = 0.0;
	auto xCont = 0.0;
	auto yCont = 0.0;
	for (const auto id : object_ids)
	{
		if (Planet* planet = findPlanetPtr(id))
		{
			tMass += planet->getMass();
			xCont += planet->getMass() * planet->getPosition().x;
			yCont += planet->getMass() * planet->getPosition().y;
		}
	}
	return sf::Vector3f(xCont / tMass, yCont / tMass, tMass);
}

sf::Vector2f Space::centerOfMassVelocity(const std::vector<int> & object_ids)
{
	auto tMass = 0.0;
	auto xCont = 0.0;
	auto yCont = 0.0;
	for (const auto id : object_ids)
	{
		if (Planet * planet = findPlanetPtr(id))
		{
			tMass += planet->getMass();
			xCont += planet->getMass()*planet->getVelocity().x;
			yCont += planet->getMass()*planet->getVelocity().y;
		}
	}
	return sf::Vector2f(xCont / tMass, yCont / tMass);
}

sf::Vector2f Space::centerOfMassAll()
{
	double tMass = 0;
	double xCont = 0;
	double yCont = 0;

	for (const auto& planet : planets)
	{
		if (planet.getMass() != -1)
		{
			double pMass = planet.getMass();

			tMass += pMass;
			xCont += pMass * planet.getPosition().x;
			yCont += pMass * planet.getPosition().y;
		}
	}

	if (tMass == 0) return {0, 0};
	return sf::Vector2f(xCont / tMass, yCont / tMass);
}

void Space::set_ambient_temperature(Planet& planet)
{
	planet.setTemp((planet.fusionEnergy() / (planet.getRadius() * planet.getRadius() * SBconst))
		+ thermalEnergyAtPosition(sf::Vector2f(planet.getPosition().x, planet.getPosition().y)) * tempConstTwo / SBconst);
}

void Space::removePlanet(const int id)
{
	if (Planet *planet = findPlanetPtr(id))
		planet->markForRemoval();
}

void Space::full_reset(sf::View& view, const sf::RenderWindow& window)
{
	// Full scene cleanup: bodies, effects/particles, all civilization state
	// (colonies, ships, life events/ticker, defensive missiles), selection/trackers
	// and transient spaceship tool state.
	planets.clear();
	pending_planets.clear();
	explosions.clear();
	starshine_fades.clear();
	torn_body_fades.clear();
	particles->clear();
	missiles.clear();
	life_events.clear();
	sim_events.clear();
	rare_worlds.clear();
	life_snapshots.clear();
	life_event_cooldown.clear();
	life_brought.clear();
	colony_ships.clear();
	colony_launch_cooldown.clear();
	hot_planets.clear();
	accelerations.clear();
	bound = Bound();
	total_mass = 0.0;
	hovered_event = -1;
	for (int i = 0; i < 3; ++i)
	{
		event_shown[i].clear();
		if (eventLabels[i])
		{
			eventLabels[i]->setText("");
			eventLabels[i]->setVisible(false);
		}
	}

	view.setCenter(0, 0);
	view.setSize(window.getSize().x, window.getSize().y);
	resetTools();
	iteration = 0;
	curr_time = 0.0;
	++sim_epoch;
	click_and_drag_handler.reset();
	camera_director.reset();
	// The player's options come back after a scenario, but a reset never turns Auto Bound on.
	const bool auto_bound = config.autobound;
	endScenario();
	if (config.autobound && !auto_bound)
	{
		config.autobound = false;
		syncConfigToWidgets();
	}
}

// The ship, and everything that points at a body.
void Space::resetTools()
{
	ship.destroy();
	// SpaceShip::destroy clears alive/landing state; also clear transient tool/
	// projectile/shield state so a fresh scene starts completely clean.
	ship.projectiles.clear();
	ship.tug_active = false;
	ship.tug_target_id = -1;
	ship.grapple.flying = false;
	ship.charge_level = 0.0;
	ship.is_charging = false;
	ship.shoot_cooldown = 0;
	ship.shield_active_timer = 0.0f;
	ship.shield_energy = SHIELD_MAX_ENERGY;
	ship.shield_recovery_pause_timer = 0;
	object_info.deactivate();
	object_tracker.deactivate();
	system_insight.clear_selection();
}

void Space::fadeStarshine(const Planet& star)
{
	starshine_fades.push_back({ { star.getPosition(), star.getVelocity(), static_cast<int>(STARSHINE_FADE_LIFETIME) }, star.getRadius(), star.getTemp() });
}

// How much of the wanted dust may be made, when dust may fill this share of the user's max_particles
// option. Beyond that it takes the place of old dust, so there is never more than before.
// The caller still draws the random numbers for all it wanted: dust must not change what bodies do.
size_t Space::makeDustRoom(size_t wanted, double share)
{
	const auto limit = static_cast<size_t>(std::clamp(config.max_particles, MAX_PARTICLES_MIN, MAX_PARTICLES_MAX));
	const auto cap = static_cast<size_t>(share * limit);
	const size_t room = particles->size() < cap ? cap - particles->size() : 0;
	if (room > 0)
		spare_dust = 0;
	wanted = std::min(wanted, cap);
	if (wanted <= room)
		return wanted;

	// Looking for old dust takes time, and a stream needs a little in every update: some is made ahead.
	const size_t missing = wanted - room;
	const size_t free = particles->size() < limit ? limit - particles->size() : 0;
	size_t usable = std::min(spare_dust, free);
	if (usable < missing)
	{
		const size_t removed = particles->remove_spent(std::max(missing - usable, limit / 100), dust_in_view, curr_time);
		spare_dust = usable + removed;
		usable = spare_dust;
	}
	const size_t taken = std::min(missing, usable);
	spare_dust -= taken;
	return room + taken;
}

// With a heavy body: torn by its tides. Pieces and dust take over the stretched shape, as hot as
// it was, and move on towards its two tips: a line, then an arc, then a ring.
// Without: pieces and dust fill the disc of the body. A body without a composition leaves star ash.
std::vector<int> Space::disintegratePlanet(Planet planet, const Planet* heavy)
{
	const auto match = std::find_if(planets.begin(), planets.end(),
		[&planet](const auto& p) { return p.getId() == planet.getId(); });

	if (match == planets.end())
		return {};

	if (planet.isMainSequenceStar() && !heavy) // tides: its pieces take over the light
		fadeStarshine(planet);

	if (!RocheLimit::hasMinimumBreakupSize(match->getMass()))
		return {};

	const auto& particles_by_rad = [&]()
	{
		// Non-linear relationship: fewer particles for small bodies
		// Base count scaled by radius^1.5 or similar
		double rad = planet.getRadius();
		if (heavy)
			return static_cast<size_t>(BREAKUP_DUST * rad);
		return static_cast<size_t>(25 * rad * std::sqrt(rad));
	};

	const double radius = planet.getRadius();
	std::optional<TidalShape> shape;
	if (heavy)
	{
		shape.emplace(planet, *heavy);
		torn_body_fades.push_back({ planet, heavy->getId() });
		torn_body_fades.back().body.setTornFrom(-1, false); // not one of the pieces of an earlier one
	}
	const double tidal_temp = std::max(planet.getTemp(), BREAKUP_MIN_TEMP);

	const double inner_heat = heavy && planet.hasStellarInterior() ? INNER_HEAT : 0.0;

	const size_t n_dust_wanted = particles_by_rad();
	const size_t n_dust_particles = makeDustRoom(n_dust_wanted);
	for (size_t i = 0; i < n_dust_wanted; i++)
	{
		const auto place = heavy ? uniform_random(-1.0, 1.0) : 0.0;
		const auto disc = random_vector(heavy ? 1.0 : radius);
		sf::Vector2f rnd_vel = random_vector(heavy ? 7.0 : 20.0);
		rnd_vel *= static_cast<float>(CREATEDUSTSPEEDMULT);
		const auto [offset, velocity] = shape ? shape->dust(place, disc, rnd_vel) : TidalShape::Part{ disc, rnd_vel };
		const auto scatter_pos = planet.getPosition() + offset;
		const auto scatter_vel = planet.getVelocity() + velocity;
		const auto lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX);

		double p_temp = heavy ? tidal_temp * uniform_random(0.9, 1.1) : planet.getTemp();
		if (!heavy && uniform_random(0, 100) < 15) p_temp *= 2.5; // 15% of particles are much hotter/glowing

		if (i < n_dust_particles)
			addParticle(scatter_pos, scatter_vel, 2, lifespan, p_temp, inner_heat);
	}

	recordEvent("BREAKUP", planet, heavy ? heavy->getId() : -1);
	const double n_planets = heavy ? RocheLimit::pieceCount(planet.getMass()) : std::floor(planet.getMass() / RocheLimit::MINIMUM_BREAKUP_SIZE);
	const auto mass_per_planet = planet.getMass() / n_planets;

	std::vector<int> generated_ids;
	for (int n = 0; n < n_planets; n++)
	{
		Planet p(mass_per_planet, planet.getPosition().x, planet.getPosition().y, 
			planet.getVelocity().x, planet.getVelocity().y);

		// The pieces have no air. Their size depends on what they are made of.
		PlanetState rest;
		if (const Composition& whole = planet.getComposition(); whole.known())
		{
			const int count = static_cast<int>(n_planets);
			rest.made = piece(whole, 2 * n < count ? count - 1 - 2 * n : 2 * n - count, count); // the core in the middle of the line
		}
		else
		{
			const simrng::StreamScope random(simrng::Stream::Composition);
			rest.made = starAsh(simrng::engine());
		}
		p.setComposition(rest.made);
		p.startDense();

		if (shape)
		{
			const auto [offset, velocity] = shape->piece((2.0 * n + 1.0) / n_planets - 1.0, uniform_random(-1.0, 1.0), p.getRadius());
			p.setPosition(planet.getPosition() + offset);
			p.setVelocity(planet.getVelocity() + velocity);
			p.setTornFrom(planet.getId(), planet.hasStellarInterior());
		}
		else
		{
			const float offset_dist = uniform_random(0.0, std::max(0.0, planet.getRadius() - p.getRadius()));
			const float angle_offset = uniform_random(0.0, 2.0 * PI);
			p.setPosition(planet.getPosition() + sf::Vector2f(cos(angle_offset) * offset_dist, sin(angle_offset) * offset_dist));
		}
		p.setTemp(heavy ? tidal_temp * uniform_random(0.9, 1.1) : uniform_random(3500., 6000.));

		// Life in the ground goes with them, where it is not burnt.
		rest.luck = p.getPlanet().luck;
		rest.core = planet.isWorld() ? std::max(planet.getCore(), p.getTemp()) : p.getTemp();
		if (planet.isWorld())
		{
			const PlanetState whole = planet.getPlanet();
			rest.form = whole.form;
			rest.life[GROUND] = PlanetRules::groundLifeAfter(whole, p.getTemp() - planet.getTemp());
		}
		p.setPlanet(rest);
		p.setPiece(true);

		generated_ids.push_back(addPlanet(std::move(p)));
	}

	for (const auto & id : generated_ids)
	{
		if (Planet* p = findPlanetPtr(id))
		{
			for (const auto & id2 : generated_ids)
				p->registerIgnoredId(id2);
			p->setDisintegrationGraceTime(uniform_random(MIN_DT_DISINTEGRATE_GRACE_PERIOD, MAX_DT_DISINTEGRATE_GRACE_PERIOD), curr_time);
		}
	}

	removePlanet(planet.getId());

	return generated_ids;
}

// Stellar fuel depletion — star dies, leaves remnant
void Space::killBurntOutStars()
{
	for (auto& planet : planets)
	{
		if (planet.isFuelDepleted())
		{
			const double mass = planet.getMass();
			const sf::Vector2f pos = planet.getPosition();
			const sf::Vector2f vel = planet.getVelocity();

			// Determine remnant fraction based on original mass
			double remnantFraction;
			BodyType remnantType;
			if (mass < WHITEDWARF_PROGENITOR_LIMIT)
			{
				remnantFraction = 0.6;
				remnantType = WHITEDWARF;
			}
			else if (mass < TOV_LIMIT)
			{
				remnantFraction = 0.2;
				remnantType = NEUTRONSTAR;
			}
			else
			{
				remnantFraction = 0.4;
				remnantType = BLACKHOLE;
			}

			// Explode only the ejected mass, spawn remnant
			Planet ejecta(planet);
			ejecta.setMass(mass * (1.0 - remnantFraction));
			ejecta.updateRadiAndType();
			ejecta.setComposition({});

			CelestialBody remnant(mass * remnantFraction, pos.x, pos.y, vel.x, vel.y);
			remnant.planetType = remnantType;
			remnant.updateDensity();
			remnant.updateRadius();
			if (remnantType == WHITEDWARF)
				remnant.setTemp(INITIAL_TEMP_WHITEDWARF);
			else if (remnantType == NEUTRONSTAR)
			{
				remnant.setTemp(INITIAL_TEMP_NEUTRONSTAR);
				remnant.setSubType(rollNeutronStarSubType());
			}

			recordEvent("STAR_DEATH", planet);
			explodePlanet(ejecta, &remnant);
			removePlanet(planet.getId());

			break; // planets vector modified, restart next frame
		}
	}
}

void Space::checkChandrasekharLimit()
{
	for (auto& planet : planets)
	{
		if (planet.planetType != WHITEDWARF || planet.getMass() <= CHANDRASEKHAR_LIMIT)
			continue;

		const double mass = planet.getMass();
		const sf::Vector2f pos = planet.getPosition();
		const sf::Vector2f vel = planet.getVelocity();

		recordEvent("WHITE_DWARF_COLLAPSE", planet);
		if (uniform_random(0, 100) < 90)
		{
			// Type Ia supernova — complete detonation, no remnant
			Planet ejecta(planet);
			ejecta.updateRadiAndType();
			explodePlanet(ejecta);
			removePlanet(planet.getId());
		}
		else
		{
			// Accretion-induced collapse — becomes neutron star
			Planet ejecta(planet);
			ejecta.setMass(mass * 0.8);
			ejecta.updateRadiAndType();

			CelestialBody remnant(mass * 0.2, pos.x, pos.y, vel.x, vel.y);
			remnant.planetType = NEUTRONSTAR;
			remnant.setSubType(rollNeutronStarSubType());
			remnant.setTemp(INITIAL_TEMP_NEUTRONSTAR);
			remnant.updateDensity();
			remnant.updateRadius();

			explodePlanet(ejecta, &remnant);
			removePlanet(planet.getId());
		}

		break; // planets vector modified, restart next frame
	}
}

void Space::destroyByWeapon(Planet planet)
{
	// Too light for two pieces: it is gone with its burst of dust.
	const bool pieces = planet.getMass() >= 2 * RocheLimit::MINIMUM_BREAKUP_SIZE;
	const int id = planet.getId();
	explodePlanet(std::move(planet), nullptr, pieces);
	if (!pieces)
		removePlanet(id);
}

std::vector<int> Space::explodePlanet(Planet planet, CelestialBody* remnant, bool pieces)
{
	const float original_mass = planet.getMass();

	const sf::Vector2f original_position = { static_cast<float>(planet.getPosition().x),
										static_cast<float>(planet.getPosition().y) };

	const sf::Vector2f original_velocity = { static_cast<float>(planet.getVelocity().x),
										static_cast<float>(planet.getVelocity().y) };

	const auto lifetime = 2.5 * planet.getRadius();
	const auto size = 15.0 * planet.getRadius();

	addExplosion(original_position, size, original_velocity, lifetime);

	if (planet.isMainSequenceStar())
	{
		fadeStarshine(planet);
		planet.setComposition({});
	}

	//Fast fragments
	const auto particles_wanted = static_cast<size_t>(planet.getRadius() * 10.0);
	const size_t room = makeDustRoom(2 * particles_wanted);
	const size_t fast_count = std::min(particles_wanted, room / 2);
	const size_t slow_count = std::min(particles_wanted, room - fast_count);
	for (size_t i = 0; i < particles_wanted; i++)
	{
		const auto scatter_pos = original_position + random_vector(planet.getRadius());
		const auto scatter_vel = original_velocity + random_vector(1.5);
		const auto lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX);

		// Hot particles
		double p_temp = std::max(planet.getTemp() * 3.0, 20000.0);

		if (i < fast_count)
			addParticle(scatter_pos, scatter_vel, 2, lifespan, p_temp);
	}

	//Slow fragments
	for (size_t i = 0; i < particles_wanted; i++)
	{
		const auto scatter_pos = original_position + random_vector(planet.getRadius());
		const auto scatter_vel = original_velocity + random_vector(0.15);
		const auto lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX);

		// Hot particles
		double p_temp = std::max(planet.getTemp() * 3.0, 20000.0);

		if (i < slow_count)
			addParticle(scatter_pos, scatter_vel, 2, lifespan, p_temp);
	}

	const auto fragment_ids = pieces ? disintegratePlanet(planet) : std::vector<int>{};
	for (auto id : fragment_ids)
	{
		if (auto fragment = findPlanetPtr(id))
		{
			const sf::Vector2f fragment_pos = { static_cast<float>(fragment->getPosition().x),
													static_cast<float>(fragment->getPosition().y) };

			const sf::Vector2f to_fragment = (fragment_pos - original_position);

			const sf::Vector2f escape_speed = EXPLODE_PLANET_SPEEDMULT_OTHER * static_cast<float>(pow(original_mass, 0.3)) * to_fragment / std::max(std::hypot(to_fragment.x, to_fragment.y), 0.1f) *	
												static_cast<float>(uniform_random(0.85, 1.15));

			fragment->setVelocity(fragment->getVelocity() + escape_speed);
		}
	}

	if (remnant)
	{
		int remnantId = addPlanet(std::move(*remnant));
		if (auto* r = findPlanetPtr(remnantId))
		{
			for (int fid : fragment_ids)
			{
				r->registerIgnoredId(fid);
				if (auto* f = findPlanetPtr(fid))
					f->registerIgnoredId(remnantId);
			}
			r->setDisintegrationGraceTime(500, curr_time);
		}
	}

	return fragment_ids;
}

void Space::giveId(Planet &p)
{
	p.giveID(next_id);
	next_id += 1;
}

Planet* Space::findPlanetPtr(int id)
{
	for (auto & planet : planets)
	{
		if (planet.getId() == id)
			return &planet;
	}
	for (auto& planet : pending_planets)
	{
		if (planet.getId() == id)
			return &planet;
	}
	return nullptr;
}

void Space::giveRings(const Planet & planet, int inner, int outer)
{
	const int particle_count = 0.05*outer*outer;
	const double delta_angle = 2.0 * PI / particle_count;
	double angle = 0;

	for (int i = 0; i < particle_count; i++)
	{
		const double rad = static_cast<double>(uniform_random(inner*1000, outer*1000))/1000;
		const double speed = sqrt(G*planet.getMass() / rad);

		const auto pos = sf::Vector2f(planet.getPosition().x + cos(angle) * rad, planet.getPosition().y + sin(angle) * rad);
		const auto vel = sf::Vector2f(speed * cos(angle + PI / 2.0) + planet.getVelocity().x, speed * sin(angle + PI / 2.0) + planet.getVelocity().y);
		
		particles->add_particle(pos, vel, 1, curr_time+2000000, 500.0, true);

		angle += delta_angle;
	}
}
