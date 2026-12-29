// Random clusters and generated stable systems.
#include "space.h"

#include <algorithm>
#include <cmath>
#include "roche_limit.h"

namespace {
// Analytic mirror of the main-sequence star model in celestial_body.cpp, used to
// plan a stable system (including in the drag preview) without spawning probes.
struct GeneratedStarModel
{
	double radius;
	double habitableOrbit;
};

// Generated worlds start at least this much outside the shedding zone.
constexpr double ROCHE_MARGIN = 1.03;

// Shedding limit around a body of this mass for the rocky and terrestrial worlds of generated systems.
double worldSheddingLimit(double heavyMass)
{
	constexpr double worldDensity = 0.5; // see CelestialBody::updateVisualProperties
	return RocheLimit::zones(1.0 / worldDensity, std::cbrt(heavyMass), 0.0, false).shedding;
}

// The centre of the systems that are too small for a star. Nearly as heavy as a brown dwarf can be:
// around a lighter one the habitable world would be heated by the tides.
constexpr double SMALL_SYSTEM_DWARF_MASS = 595.0;

// The warm orbit of a world whose greenhouse atmosphere brings it to the life optimum.
double warmOrbit(double heat)
{
	const double habitableBaseTemp = static_cast<double>(LIFE_PREFERRED_TEMP) /
		(1.0 + greenHouseEffectMult * static_cast<double>(LIFE_PREFERRED_ATMO));
	return tempConstTwo * heat / habitableBaseTemp;
}

// How much lighter a proto-system has to be for all of it to start inside its circle: its
// bodies start outside the shedding zone of the centre, at least two radii of the centre out.
double protoScale(double centreMass, double restMass, int antall, double radius)
{
	const bool canBeTorn = antall > 0 && 1.4 * restMass / antall >= RocheLimit::MINIMUM_BREAKUP_SIZE;
	const double density = centreMass >= TERRESTRIALLIMIT && centreMass < BROWNDWARFLIMIT ? 0.3 : 0.5;
	double needed = 2.0 * std::cbrt(centreMass) / density;
	if (canBeTorn)
		needed = std::max(needed, ROCHE_MARGIN * worldSheddingLimit(centreMass));
	return needed > radius ? std::pow(radius / needed, 3) : 1.0;
}

GeneratedStarModel generatedStarModel(double mass)
{
	if (mass < GASGIANTLIMIT) // brown dwarf
		return { std::cbrt(mass) / DENSITY_BROWNDWARF, warmOrbit(HEAT_BROWNDWARF_MULT * mass / SBconst) };

	const double t = std::clamp((mass - GASGIANTLIMIT) / (STARLIMIT - GASGIANTLIMIT), 0.0, 1.0);
	const double temp = TEMP_STAR_LOW + t * t * (TEMP_STAR_HIGH - TEMP_STAR_LOW);
	const double density = 0.2 + (0.1 - 0.2) * t;
	const double radius = std::cbrt(mass) / density;
	return { radius, warmOrbit(radius * radius * temp) };
}

// The asteroid belt comes beyond the outermost planet. Room is kept for the heaviest planet
// that can be there, clear of its pull and of low-order resonances with it.
struct Belt
{
	double inner;
	double outer;
};

// Outer over inner edge of a belt that is squeezed to fit inside the circle.
constexpr double NARROWEST_BELT = 1.12;

// Where the belt lies when there is room for all of it.
Belt beltBeyond(double orbit, double planetMassMax, double starMass)
{
	const double hill = orbit * std::cbrt(planetMassMax / (3.0 * starMass));
	const double resonance = planetMassMax > 0.005 * starMass ? 2.12 : 1.32;
	const double min = std::max(orbit + 3.5 * hill, resonance * orbit);
	const double max = std::max(orbit * 1.45, min * 1.32);
	const double center = std::sqrt(min * max);
	const double halfLogWidth = std::min(0.18, 0.42 * std::log(max / min));
	return { center * std::exp(-halfLogWidth), center * std::exp(halfLogWidth) };
}

bool beltFits(double orbit, double planetMassMax, double starMass, double radius)
{
	return beltBeyond(orbit, planetMassMax, starMass).inner * NARROWEST_BELT <= radius;
}

double habitableMassMax(double starMass)
{
	return std::clamp(0.035 * starMass, 22.0, 55.0);
}

// The widest orbit of a moon, as a part of the parent's Hill radius.
constexpr double MOON_HILL_LIMIT = 0.33;

// In circles too small for a habitable world the centre is a world itself, this part of the circle
// in size. It has one moon, unless the circle is smaller than SMALLEST_WITH_MOON.
constexpr double CENTRE_PART = 0.25;
constexpr double SMALLEST_WITH_MOON = 20.0;

double centreWorldMass(double systemRadius)
{
	const double radius = CENTRE_PART * systemRadius;
	const double gasGiant = std::pow(radius * 0.3, 3); // densities as in CelestialBody::updateDensity
	if (gasGiant >= TERRESTRIALLIMIT)
		return std::min(gasGiant, BROWNDWARFLIMIT - 1.0);
	return std::clamp(std::pow(radius * 0.5, 3), 0.001, TERRESTRIALLIMIT - 1.0);
}
}

double Space::protoMass(int totmass, int antall, double radius)
{
	const double centre = totmass * 5.0 / 12.0; // on average
	return totmass * protoScale(centre, totmass - centre, antall, radius);
}

void Space::randomPlanets(int totmass,int antall, double radius, sf::Vector2f pos, sf::Vector2f velocity)
{
	double speedmultRandom = 0.00000070 * uniform_random(120*totmass, 150*totmass);
	double angle = 0;
	double delta_angle = 2*PI / antall;
	double centermass = uniform_random(totmass / 3 , totmass / 2);
	if (centermass <= 0) // too small a system to weigh anything
		return;
	totmass -= centermass;

	// In a small circle everything is lighter, so that the bodies can start inside it, clear of
	// the centre. The same random numbers, scaled; larger circles are not touched.
	const double scale = protoScale(centermass, totmass, antall, radius);
	centermass *= scale;
	speedmultRandom *= scale;

	Planet centerP(centermass, pos.x, pos.y, velocity.x, velocity.y);

	set_ambient_temperature(centerP);
	addPlanet(std::move(centerP));

	for (int i = 0; i < antall; i++, angle += delta_angle)
	{
		double mass = uniform_random(0.6*totmass /antall, 1.4*totmass /antall) * scale;

		Planet probe(centerP); // a copy, because a new Planet would use up random numbers
		probe.setMass(mass);
		probe.updateRadiAndType();
		const double innermost = std::max(2 * centerP.getRadius(), RocheLimit::zonesFor(probe, centerP).shedding * ROCHE_MARGIN);

		radius = std::max(radius, 2 * centerP.getRadius());
		double radius2 = uniform_random(innermost, std::max(radius, innermost));
		double randomelement1 = uniform_random(-speedmultRandom*0.5, speedmultRandom*0.5);
		double randomelement2 = uniform_random(-speedmultRandom*0.5, speedmultRandom*0.5);

		double x = cos(angle) * radius2;
		double y = sin(angle) * radius2;
		double xv = (speedmultRandom*cos(angle + 1.507) + randomelement1);
		double yv = (speedmultRandom*sin(angle + 1.507) + randomelement2);

		auto new_planet = Planet(mass, pos.x + x, pos.y + y, velocity.x + xv, velocity.y + yv);
		set_ambient_temperature(new_planet);
		addPlanet(std::move(new_planet));
	}

}

double Space::clickSystemRadius()
{
	// The lightest star, its habitable world and a belt of full width.
	const double orbit = generatedStarModel(GASGIANTLIMIT).habitableOrbit;
	return std::ceil(beltBeyond(orbit, habitableMassMax(GASGIANTLIMIT), GASGIANTLIMIT).outer);
}

namespace {
// The planets (and belt) of a system around a star or brown dwarf of this mass. Everything has
// to start inside the circle, and what is made is spread over the room there is in it.
Space::StableSystemPlan planAround(double starMass, int targetPlanets, double radius)
{
	const GeneratedStarModel model = generatedStarModel(starMass);
	const bool star = starMass >= GASGIANTLIMIT;
	Space::StableSystemPlan plan;
	plan.radius = radius;
	plan.starMass = starMass;
	plan.habitableOrbit = model.habitableOrbit;
	plan.habitableMassMax = habitableMassMax(starMass);
	plan.otherMassMax = std::clamp(0.003 * starMass, 1.8, 8.0);
	if (targetPlanets <= 0)
		return plan;

	// The belt, when there is room for one, and planets inside that.
	plan.hasAsteroidBelt = star && beltFits(model.habitableOrbit, plan.habitableMassMax, starMass, radius);

	// Hill-radius based spacing: adjacent orbits stay at least ~4 mutual Hill radii
	// apart even for the heaviest planets allowed by their mass ranges.
	const double innerLimit = std::max(1.9 * model.radius, ROCHE_MARGIN * worldSheddingLimit(starMass));
	constexpr double hillSpacing = 4.0;
	const double habPairCoeff = std::cbrt((plan.habitableMassMax + plan.otherMassMax) / (3.0 * starMass));
	const double otherPairCoeff = std::cbrt((2.0 * plan.otherMassMax) / (3.0 * starMass));
	const auto orbitRatio = [hillSpacing](double coeff)
	{
		const double c = std::min(hillSpacing * coeff * 0.5, 0.92);
		return (1.0 + c) / (1.0 - c);
	};
	const double firstStep = orbitRatio(habPairCoeff);
	const double nextStep = orbitRatio(otherPairCoeff);

	std::vector<double> innerOrbits;
	for (double orbit = model.habitableOrbit; ; )
	{
		orbit /= innerOrbits.empty() ? firstStep : nextStep;
		if (orbit < innerLimit)
			break;
		innerOrbits.push_back(orbit);
	}
	std::vector<double> outerOrbits;
	for (double orbit = model.habitableOrbit; static_cast<int>(outerOrbits.size()) < targetPlanets; )
	{
		orbit *= outerOrbits.empty() ? firstStep : nextStep;
		if (plan.hasAsteroidBelt ? !beltFits(orbit, plan.otherMassMax, starMass, radius) : orbit > radius)
			break;
		outerOrbits.push_back(orbit);
	}

	size_t inner = 0;
	size_t outer = 0;
	bool takeInner = true;
	while (static_cast<int>(1 + inner + outer) < targetPlanets &&
		(inner < innerOrbits.size() || outer < outerOrbits.size()))
	{
		if (inner < innerOrbits.size() && (takeInner || outer >= outerOrbits.size()))
			++inner;
		else
			++outer;
		takeInner = !takeInner;
	}
	innerOrbits.resize(inner);
	outerOrbits.resize(outer);

	// The orbits beyond the habitable one move apart, until the last one (and the belt behind
	// it) is at the edge of the circle. All steps between them grow alike.
	if (!outerOrbits.empty())
	{
		const double habitable = model.habitableOrbit;
		const double farthest = plan.hasAsteroidBelt
			? radius / beltBeyond(1.0, plan.otherMassMax, starMass).outer
			: 0.9 * radius; // room for a moon
		const double last = outerOrbits.back();
		if (farthest > last)
		{
			const double widen = std::log(farthest / habitable) / std::log(last / habitable);
			for (double& orbit : outerOrbits)
				orbit = habitable * std::pow(orbit / habitable, widen);
		}
	}

	plan.orbits.assign(innerOrbits.rbegin(), innerOrbits.rend());
	plan.orbits.push_back(model.habitableOrbit);
	plan.orbits.insert(plan.orbits.end(), outerOrbits.begin(), outerOrbits.end());
	plan.planetCount = static_cast<int>(plan.orbits.size());
	// Around a brown dwarf there is no room for a moon of the habitable world.
	plan.hasMoon = star && radius >= model.habitableOrbit *
		(1.0 + MOON_HILL_LIMIT * std::cbrt(plan.habitableMassMax / (3.0 * starMass)));

	if (plan.hasAsteroidBelt)
	{
		const double outermost = plan.orbits.back();
		const Belt belt = beltBeyond(outermost,
			outermost == plan.habitableOrbit ? plan.habitableMassMax : plan.otherMassMax, starMass);
		// Its outer edge is the circle: farther out than it has to be, or squeezed.
		plan.beltInner = std::max(belt.inner, radius * belt.inner / belt.outer);
		plan.beltOuter = radius;
	}
	return plan;
}
}

Space::StableSystemPlan Space::planStableSystem(double starMassHint, int requestedPlanets, double systemRadius)
{
	const int targetPlanets = std::clamp(requestedPlanets, 0, 6);
	const double radius = std::max(systemRadius, 0.0);

	// The lightest star as long as its warm orbit fits, then a brown dwarf, then no habitable world.
	if (radius < generatedStarModel(GASGIANTLIMIT).habitableOrbit)
	{
		if (radius >= generatedStarModel(SMALL_SYSTEM_DWARF_MASS).habitableOrbit)
			return planAround(SMALL_SYSTEM_DWARF_MASS, targetPlanets, radius);

		StableSystemPlan plan;
		plan.radius = radius;
		plan.starMass = centreWorldMass(radius);
		plan.hasMoon = radius >= SMALLEST_WITH_MOON;
		plan.moonOrbit = plan.hasMoon ? 0.85 * radius : 0.0;
		return plan;
	}

	// The heaviest star, up to the hint, that leaves room for all the planets and the belt, with a
	// planet beyond the habitable world so that the circle is filled. Where no star has room for
	// that, the heaviest with the most planets.
	StableSystemPlan best;
	double starMass = std::clamp(starMassHint, GASGIANTLIMIT, STARLIMIT * 0.9);
	while (true)
	{
		const double orbit = generatedStarModel(starMass).habitableOrbit;
		if (starMass <= GASGIANTLIMIT ||
			(orbit <= radius * 0.4 && beltFits(orbit, habitableMassMax(starMass), starMass, radius)))
		{
			StableSystemPlan plan = planAround(starMass, targetPlanets, radius);
			const bool all = plan.planetCount >= targetPlanets;
			if (all && plan.orbits.back() > plan.habitableOrbit)
				return plan;
			if (best.starMass <= 0.0 || plan.planetCount > best.planetCount)
				best = std::move(plan);
		}
		if (starMass <= GASGIANTLIMIT)
			return best;
		starMass = std::max(starMass * 0.97, GASGIANTLIMIT);
	}
}

void Space::generateStableSystem(double starMass, int numPlanets, double systemRadius, sf::Vector2f pos, sf::Vector2f velocity)
{
	const StableSystemPlan plan = planStableSystem(starMass, numPlanets, systemRadius);
	const double bestMass = plan.starMass;
	if (bestMass <= 0.0)
		return;

	if (plan.planetCount <= 0)
	{
		// A circle this small holds a world and at most its moon.
		double moonMass = 0.0;
		double angle = 0.0;
		if (plan.hasMoon)
		{
			moonMass = bestMass * uniform_random(0.002, 0.004);
			angle = uniform_random(0.0, 2.0 * PI);
		}
		const double speed = plan.hasMoon ? std::sqrt(G * (bestMass + moonMass) / plan.moonOrbit) : 0.0;
		const double part = moonMass / (bestMass + moonMass); // the centre's share of the circling
		const double ux = -speed * std::sin(angle);
		const double uy = speed * std::cos(angle);
		Planet centre(bestMass, pos.x, pos.y, velocity.x - part * ux, velocity.y - part * uy);
		set_ambient_temperature(centre);
		addPlanet(std::move(centre));
		if (plan.hasMoon)
		{
			Planet moon(moonMass, pos.x + plan.moonOrbit * std::cos(angle), pos.y + plan.moonOrbit * std::sin(angle),
				velocity.x + (1.0 - part) * ux, velocity.y + (1.0 - part) * uy);
			set_ambient_temperature(moon);
			addPlanet(std::move(moon));
		}
		return;
	}

	struct GeneratedPlanet
	{
		double orbit;
		double mass;
		double angle;
		double ux;
		double uy;
		bool habitable;
	};

	// Draw every planet first so the star can recoil against their total momentum.
	std::vector<GeneratedPlanet> planets;
	planets.reserve(plan.planetCount);
	const double baseAngle = uniform_random(0.0, 2.0 * PI);
	const double angleStep = plan.planetCount > 0 ? 2.0 * PI / plan.planetCount : 0.0;
	const double otherMassMin = std::max(0.6, 0.4 * plan.otherMassMax);
	double momentumX = 0.0;
	double momentumY = 0.0;
	double totalMass = bestMass;

	for (int i = 0; i < plan.planetCount; ++i)
	{
		const double orbit = plan.orbits[i];
		const bool habitable = std::abs(orbit - plan.habitableOrbit) <= 1e-6 * std::max(1.0, plan.habitableOrbit);
		const double mass = habitable
			? uniform_random(16.0, plan.habitableMassMax)   // safely TERRESTRIAL
			: uniform_random(otherMassMin, plan.otherMassMax);
		const double angle = baseAngle + i * angleStep + uniform_random(-0.25, 0.25) * angleStep;
		const double speed = std::sqrt(G * (bestMass + mass) / orbit);
		const double ux = -speed * std::sin(angle);
		const double uy = speed * std::cos(angle);
		planets.push_back({ orbit, mass, angle, ux, uy, habitable });
		momentumX += mass * ux;
		momentumY += mass * uy;
		totalMass += mass;
	}

	// The planets, moons, asteroids and dust all build on the star's velocity.
	const double starVx = velocity.x - momentumX / totalMass;
	const double starVy = velocity.y - momentumY / totalMass;

	Planet star(bestMass, pos.x, pos.y, starVx, starVy);
	const double starThermalOutput = star.emitsHeat() ? star.giveThermalEnergy(1) : 0.0;
	const double thermalPerUnit = starThermalOutput * tempConstTwo / SBconst;

	addPlanet(std::move(star));

	for (const auto& spec : planets)
	{
		const double x = pos.x + spec.orbit * std::cos(spec.angle);
		const double y = pos.y + spec.orbit * std::sin(spec.angle);
		const double vx = starVx + spec.ux;
		const double vy = starVy + spec.uy;
		const double equilibriumTemp = thermalPerUnit / std::max(spec.orbit, 1.0);

		Planet planet(spec.mass, x, y, vx, vy);
		const double parentRadius = planet.getRadius();
		if (spec.habitable)
		{
			// Tune atmosphere and temperature so the planet sits at the life optimum
			// (298 K with the 300-unit atmosphere's greenhouse warming).
			planet.setAtmospherePotensial(LIFE_PREFERRED_ATMO);
			planet.setAtmosphere(LIFE_PREFERRED_ATMO);
			planet.setTemp(LIFE_PREFERRED_TEMP);
		}
		else
		{
			planet.setTemp(equilibriumTemp + planet.fusionEnergy() / (planet.getRadius() * planet.getRadius() * SBconst));
		}
		addPlanet(std::move(planet));

		// Moons: guaranteed for the habitable world, occasional small moons elsewhere.
		bool spawnMoon = false;
		double moonMass = 0.0;
		if (spec.habitable)
		{
			spawnMoon = plan.hasMoon;
			moonMass = uniform_random(0.25, 1.2);
		}
		else if (spec.mass >= 1.2 && uniform_random(0.0, 1.0) < 0.55)
		{
			spawnMoon = true;
			moonMass = uniform_random(0.03, std::min(0.8, 0.05 * spec.mass));
		}
		if (!spawnMoon)
			continue;

		const double parentHill = spec.orbit * std::cbrt(spec.mass / (3.0 * bestMass));
		const double moonRadius = std::cbrt(moonMass) / 0.5;
		double moonOrbit = parentHill * uniform_random(0.18, 0.28);
		const double minClearance = std::max(2.8 * (parentRadius + moonRadius), ROCHE_MARGIN * worldSheddingLimit(spec.mass));
		if (moonOrbit < minClearance)
			moonOrbit = minClearance * 1.02;
		if (moonOrbit > MOON_HILL_LIMIT * parentHill || spec.orbit + moonOrbit > plan.radius)
			continue;

		const double moonAngle = uniform_random(0.0, 2.0 * PI);
		const double moonSpeed = std::sqrt(G * (spec.mass + moonMass) / moonOrbit);
		const double moonX = x + moonOrbit * std::cos(moonAngle);
		const double moonY = y + moonOrbit * std::sin(moonAngle);
		const double moonVx = vx - moonSpeed * std::sin(moonAngle);
		const double moonVy = vy + moonSpeed * std::cos(moonAngle);
		Planet moon(moonMass, moonX, moonY, moonVx, moonVy);
		moon.setTemp(equilibriumTemp);
		addPlanet(std::move(moon));
	}

	// Asteroid belt and its dust.
	if (!plan.hasAsteroidBelt)
		return;

	constexpr int asteroidCount = 24;
	for (int i = 0; i < asteroidCount; ++i)
	{
		const double orbit = uniform_random(plan.beltInner, plan.beltOuter);
		const double angle = uniform_random(0.0, 2.0 * PI);
		const double mass = uniform_random(0.005, 0.03);
		const double speed = std::sqrt(G * (bestMass + mass) / orbit) * uniform_random(0.998, 1.002);
		const double x = pos.x + orbit * std::cos(angle);
		const double y = pos.y + orbit * std::sin(angle);
		const double vx = starVx - speed * std::sin(angle);
		const double vy = starVy + speed * std::cos(angle);
		Planet asteroid(mass, x, y, vx, vy);
		asteroid.setTemp(thermalPerUnit / std::max(orbit, 1.0));
		addPlanet(std::move(asteroid));
	}

	const size_t particle_cap = static_cast<size_t>(std::clamp(config.max_particles, MAX_PARTICLES_MIN, MAX_PARTICLES_MAX));
	const size_t dustRoom = particles->size() < particle_cap
		? particle_cap - particles->size() : 0;
	const int dustCount = static_cast<int>(std::min<size_t>(120, dustRoom));
	for (int i = 0; i < dustCount; ++i)
	{
		const double orbit = uniform_random(plan.beltInner, plan.beltOuter);
		const double angle = uniform_random(0.0, 2.0 * PI);
		const double speed = std::sqrt(G * bestMass / orbit) * uniform_random(0.995, 1.005);
		const sf::Vector2f p(pos.x + orbit * std::cos(angle), pos.y + orbit * std::sin(angle));
		const sf::Vector2f v(starVx - speed * std::sin(angle), starVy + speed * std::cos(angle));
		const double lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX) * 10.0;
		const double size = uniform_random(0.5, 1.0);
		const double temp = thermalPerUnit / std::max(orbit, 1.0) * uniform_random(0.8, 1.2);
		addParticle(p, v, size, lifespan, temp);
	}
}
