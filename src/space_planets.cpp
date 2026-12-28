// The life of bodies: adding, finding, removing, breaking up, exploding, stellar deaths and reset.
#include "space.h"

#include <algorithm>
#include <cmath>
#include "rng.h"
#include "roche_limit.h"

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
	

	pending_planets.push_back(std::move(p));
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
	particles->clear();
	trail.clear();
	missiles.clear();
	life_events.clear();
	sim_events.clear();
	life_snapshots.clear();
	life_event_cooldown.clear();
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
	const auto long_range_luminosity = 30 * sqrt(star.fusionEnergy());
	const auto short_range_luminosity = 1.5 * star.getRadius();
	addStarshineFade(star.getPosition(), star.getVelocity(), star.getStarCol(), long_range_luminosity, short_range_luminosity, STARSHINE_FADE_LIFETIME);
}

// Room for more dust, when it may fill this share of the user's max_particles option.
size_t Space::dustRoom(double share) const
{
	const auto cap = static_cast<size_t>(share * std::clamp(config.max_particles, MAX_PARTICLES_MIN, MAX_PARTICLES_MAX));
	return particles->size() < cap ? cap - particles->size() : 0;
}

// With a heavy body: torn by its tides. The pieces start where the body was and as hot. The
// first along the path are faster and the last slower: a line, then an arc, then a ring.
// Without: pieces fill the disc of the body.
std::vector<int> Space::disintegratePlanet(Planet planet, const Planet* heavy)
{
	const auto match = std::find_if(planets.begin(), planets.end(),
		[&planet](const auto& p) { return p.getId() == planet.getId(); });

	if (match == planets.end())
		return {};

	if (planet.isMainSequenceStar())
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
	sf::Vector2f half_line, spread; // of the first piece compared with the middle; opposite for the last
	if (heavy)
	{
		const sf::Vector2f along = planet.getVelocity() - heavy->getVelocity();
		const float speed = std::hypot(along.x, along.y);
		const sf::Vector2f path = speed > 0 ? along / speed : sf::Vector2f(1, 0);
		half_line = static_cast<float>(BREAKUP_LINE_LENGTH * radius) * path;
		spread = static_cast<float>(BREAKUP_SPREAD) * along;
	}

	const double tidal_temp = std::max(planet.getTemp(), BREAKUP_MIN_TEMP);

	const auto n_dust_particles = std::min(dustRoom(), particles_by_rad());
	for (size_t i = 0; i < n_dust_particles; i++)
	{
		const auto place = heavy ? static_cast<float>(uniform_random(-1.0, 1.0)) : 0.0f;
		const auto scatter_pos = planet.getPosition() + place * half_line + random_vector(heavy ? 0.8 * radius * (1.4 - std::abs(place)) : radius); // together about a disc
		sf::Vector2f rnd_vel = random_vector(heavy ? 7.0 : 20.0);
		rnd_vel *= static_cast<float>(CREATEDUSTSPEEDMULT);
		const auto scatter_vel = planet.getVelocity() + place * spread + rnd_vel;
		const auto lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX);

		double p_temp = heavy ? tidal_temp * uniform_random(0.9, 1.1) : planet.getTemp();
		if (!heavy && uniform_random(0, 100) < 15) p_temp *= 2.5; // 15% of particles are much hotter/glowing

		addParticle(scatter_pos, scatter_vel, 2, lifespan, p_temp);
	}

	recordEvent("BREAKUP", planet, heavy ? heavy->getId() : -1);
	const double n_planets = heavy ? RocheLimit::pieceCount(planet.getMass()) : std::floor(planet.getMass() / RocheLimit::MINIMUM_BREAKUP_SIZE);
	const auto mass_per_planet = planet.getMass() / n_planets;

	std::vector<int> generated_ids;
	for (int n = 0; n < n_planets; n++)
	{
		Planet p(mass_per_planet, planet.getPosition().x, planet.getPosition().y, 
			planet.getVelocity().x, planet.getVelocity().y);

		const float offset_dist = uniform_random(0.0, planet.getRadius() - p.getRadius());
		const float angle_offset = uniform_random(0.0, 2.0 * PI);
		const sf::Vector2f scatter(cos(angle_offset) * offset_dist, sin(angle_offset) * offset_dist);

		const auto place = heavy ? static_cast<float>((2.0 * n + 1.0) / n_planets - 1.0) : 0.0f; // evenly from -1 to 1 keeps the momentum
		p.setPosition(planet.getPosition() + place * half_line + (heavy ? 0.9f - 0.7f * std::abs(place) : 1.0f) * scatter);
		p.setVelocity(planet.getVelocity() + place * spread);
		p.setTemp(heavy ? tidal_temp * uniform_random(0.9, 1.1) : uniform_random(3500., 6000.));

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

std::vector<int> Space::explodePlanet(Planet planet, CelestialBody* remnant)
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
		fadeStarshine(planet);

	//Fast fragments
	const size_t particle_cap = static_cast<size_t>(std::clamp(config.max_particles, MAX_PARTICLES_MIN, MAX_PARTICLES_MAX));
	auto particleRoom = [&]() -> int {
		return static_cast<int>(particles->size() < particle_cap ? particle_cap - particles->size() : 0);
	};
	int particle_budget = particleRoom();
	int particle_count = std::min(static_cast<int>(planet.getRadius() * 10.0), particle_budget / 2);
	for (int i = 0; i < particle_count; i++)
	{
		const auto scatter_pos = original_position + random_vector(planet.getRadius());
		const auto scatter_vel = original_velocity + random_vector(1.5);
		const auto lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX);

		// Hot particles
		double p_temp = std::max(planet.getTemp() * 3.0, 20000.0);

		addParticle(scatter_pos, scatter_vel, 2, lifespan, p_temp);
	}

	//Slow fragments
	particle_budget = particleRoom();
	particle_count = std::min(static_cast<int>(planet.getRadius() * 10.0), particle_budget);
	for (int i = 0; i < particle_count; i++)
	{
		const auto scatter_pos = original_position + random_vector(planet.getRadius());
		const auto scatter_vel = original_velocity + random_vector(0.15);
		const auto lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX);

		// Hot particles
		double p_temp = std::max(planet.getTemp() * 3.0, 20000.0);

		addParticle(scatter_pos, scatter_vel, 2, lifespan, p_temp);
	}

	const auto fragment_ids = disintegratePlanet(planet);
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
