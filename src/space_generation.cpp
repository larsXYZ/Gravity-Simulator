// Random clusters and generated stable systems.
#include "space.h"

#include <algorithm>
#include <cmath>
#include "rng.h"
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

// Shedding limit around a body of this mass for rocky and terrestrial worlds of this density.
double worldSheddingLimit(double heavyMass, double density)
{
	return RocheLimit::zones(1.0 / density, std::cbrt(heavyMass), 0.0, false).shedding;
}

// The centre of the systems that are too small for a star. Nearly as heavy as a brown dwarf can be:
// around a lighter one the habitable world would be heated by the tides.
constexpr double SMALL_SYSTEM_DWARF_MASS = 595.0;

// Where a source of this heat gives this warmth (K, without air).
double orbitOfWarmth(double heat, double warmth)
{
	return tempConstTwo * heat / warmth;
}

GeneratedStarModel generatedStarModel(double mass)
{
	if (mass < GASGIANTLIMIT) // brown dwarf
		return { std::cbrt(mass) / DENSITY_BROWNDWARF, orbitOfWarmth(HEAT_BROWNDWARF_MULT * mass / SBconst, HABITABLE_WARMTH_DWARF) };

	const double t = std::clamp((mass - GASGIANTLIMIT) / (STARLIMIT - GASGIANTLIMIT), 0.0, 1.0);
	const double temp = TEMP_STAR_LOW + t * t * (TEMP_STAR_HIGH - TEMP_STAR_LOW);
	const double density = 0.2 + (0.1 - 0.2) * t;
	const double radius = std::cbrt(mass) / density;
	return { radius, orbitOfWarmth(radius * radius * temp, HABITABLE_WARMTH) };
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

// Beyond a planet that is more than this part of the star, the belt starts twice as far out.
constexpr double OUTER_PART_MAX = 0.0125;

// Where the belt lies when there is room for all of it.
Belt beltBeyond(double orbit, double planetMassMax, double starMass)
{
	const double hill = orbit * std::cbrt(planetMassMax / (3.0 * starMass));
	const double resonance = planetMassMax > OUTER_PART_MAX * starMass ? 2.12 : 1.32;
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

// The habitable world is always terrestrial. The others are rocky, from ASTEROID_LIMIT on, or beyond the habitable
// one also heavier giants, from GIANT_PART of the heaviest on.
constexpr double HABITABLE_MASS_MIN = ROCKYLIMIT + 0.5;
double rockyMassMax(double starMass) { return std::clamp(0.003 * starMass, 5.5, 8.0); }
constexpr double GIANT_PART = 0.7;
double giantMassMax(double starMass) { return std::max(0.0049 * starMass, 7.2); }

// Moons: that of the habitable world is a world too where the tides leave room for one, up to MOON_PART of its
// mass. All others are asteroids.
constexpr double WORLD_MOON_MAX = 8.0;
constexpr double MOON_PART = 0.25;
// Closer than this part of the stretching zone, tides heat a moon that can be torn.
constexpr double WARMING_TIDES = 0.92;

// How often a world beyond the habitable one is a giant, and the moon of the habitable one is habitable too.
constexpr double GIANT_CHANCE = 0.4;
constexpr double LIVING_MOON_CHANCE = 0.5;

// Neighbouring orbits are at least this many mutual Hill radii apart. Few planets can be closer together:
// with more than CLOSE_PLANETS at the smaller distance some are lost within an hour.
double hillSpacing(int planets)
{
	constexpr int CLOSE_PLANETS = 4;
	return planets <= CLOSE_PLANETS ? 3.4 : 4.0;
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
	return std::clamp(std::pow(radius * EARTH_DENSITY, 3), 0.001, TERRESTRIALLIMIT - 1.0);
}
}

// A proto-system: a centre, and around it clouds and, one body in so many, a rock. The best of many
// recipes that were run for a long time: most of the mass stays, some of it in orbit, and worlds come out.
namespace {
constexpr double PROTO_MASS = 133.9;		// all of it, per cube root of the radius of the circle
constexpr double PROTO_CENTRE_LOW = 0.42;	// part of the mass in the centre
constexpr double PROTO_CENTRE_HIGH = 0.50;
constexpr double PROTO_CENTRE_MAX = 595.0;	// no star at the start
constexpr double PROTO_OBJECTS = 0.55;		// bodies around the centre, per radius of the circle
constexpr double PROTO_OBJECTS_MAX = 0.8;	// more in small circles, where bodies would be heavy
constexpr double PROTO_BODY_MEAN = 3.0;		// the mean mass is at most this; in small circles all is lighter
constexpr double PROTO_BODY_MAX = 4.9;		// nobody but the centre starts at ASTEROID_LIMIT or more
constexpr double PROTO_BODY_SPREAD = 0.4;	// of the mass of a body, either way
constexpr int PROTO_ROCK_EVERY = 4;
constexpr double PROTO_ROCK_WEIGHT = 1.8;	// rocks are heavier than clouds, and lie further out
constexpr double PROTO_SPEED = 0.97;		// of a round orbit
constexpr double PROTO_WILD = 0.5;			// random speed along x and y, at most this part of the above
}

Space::ProtoPlan Space::protoPlan(double radius)
{
	if (radius <= 0.0)
		return {};
	const double total = PROTO_MASS * std::cbrt(radius);
	const double rest = total - std::min(total * (PROTO_CENTRE_LOW + PROTO_CENTRE_HIGH) / 2, PROTO_CENTRE_MAX);
	const double wanted = std::max(PROTO_OBJECTS * radius, rest / PROTO_BODY_MEAN);
	const int objects = std::max(1, static_cast<int>(std::lround(std::min(PROTO_OBJECTS_MAX * radius, wanted))));
	return { objects, total * std::min(1.0, objects * PROTO_BODY_MEAN / rest) };
}

void Space::randomPlanets(double radius, sf::Vector2f pos, sf::Vector2f velocity)
{
	const int objects = protoPlan(radius).objects; // not from the random numbers, so that the preview knows it
	if (objects <= 0)
		return;
	const double total = PROTO_MASS * std::cbrt(radius);
	double centreMass = std::min(total * uniform_random(PROTO_CENTRE_LOW, PROTO_CENTRE_HIGH), PROTO_CENTRE_MAX);
	double rest = total - centreMass;
	const double lighter = std::min(1.0, objects * PROTO_BODY_MEAN / rest);
	centreMass *= lighter;
	rest *= lighter;

	Planet centre(centreMass, pos.x, pos.y, velocity.x, velocity.y);
	set_ambient_temperature(centre);
	const double clearOfCentre = 2 * centre.getRadius();
	addPlanet(std::move(centre));

	// Bodies heavy enough to be torn start outside the zone where the centre would tear them.
	const double clearOfTides = ROCHE_MARGIN * worldSheddingLimit(centreMass, EARTH_DENSITY / LARGEST_WORLD);
	const double cloudMass = rest / objects * PROTO_ROCK_EVERY / (PROTO_ROCK_EVERY - 1 + PROTO_ROCK_WEIGHT);
	const double turn = uniform_random(0.0, 2.0 * PI);

	for (int i = 0; i < objects; i++)
	{
		const bool rock = i % PROTO_ROCK_EVERY == 0;
		const double mass = std::min(PROTO_BODY_MAX, cloudMass * (rock ? PROTO_ROCK_WEIGHT : 1.0)
			* uniform_random(1.0 - PROTO_BODY_SPREAD, 1.0 + PROTO_BODY_SPREAD));

		// Where between the innermost place and the edge: clouds evenly, rocks more towards the edge.
		const double u = uniform_random(0.0, 1.0);
		const double part = rock ? std::sqrt(u) : u;
		double inner = clearOfCentre;
		if (RocheLimit::hasMinimumBreakupSize(mass))
			inner = std::max(inner, clearOfTides);
		inner = std::min(inner, radius); // the circle holds, however small
		const double distance = inner + (radius - inner) * part;

		// Near the speed of a round orbit for the mass inside this distance (the centre, and about that
		// part of the rest), so that the system neither falls into the centre nor flies apart.
		const double speed = PROTO_SPEED * std::sqrt(G * (centreMass + rest * part) / distance);
		const double angle = turn + 2.0 * PI * i / objects;
		const double along = uniform_random(-PROTO_WILD, PROTO_WILD);
		const double across = uniform_random(-PROTO_WILD, PROTO_WILD);
		Planet body(mass, pos.x + distance * std::cos(angle), pos.y + distance * std::sin(angle),
			velocity.x + speed * (along - std::sin(angle)), velocity.y + speed * (across + std::cos(angle)));
		if (!rock) // the rocks are asteroids or worlds as everywhere
			body.setComposition(protoCloudComposition());
		set_ambient_temperature(body);
		addPlanet(std::move(body));
	}
}

double Space::clickSystemRadius()
{
	// The lightest star, its habitable world and a belt of full width.
	const double orbit = generatedStarModel(GASGIANTLIMIT).habitableOrbit;
	return std::ceil(beltBeyond(orbit, habitableMassMax(GASGIANTLIMIT), GASGIANTLIMIT).outer);
}

namespace {
// Makes it a world that can come alive in a place of this warmth: of a habitable composition, with air in which
// its sea stays open, a molten core for a magnetic field, and no life yet.
void makeMild(Planet& planet, const Composition& made, double warmth)
{
	constexpr double CORE = 5500;	// K
	PlanetState world = planet.getPlanet();
	world.made = made;
	world.core = CORE;
	world.made.air = PlanetRules::mildAir(warmth, PlanetRules::coreWarmth(world), false);
	planet.setPlanet(world);
	planet.setTemp((warmth + PlanetRules::coreWarmth(world)) * (1.0 + PlanetRules::greenhouseOf(world)));
}

// What a planet or moon of a generated system is made of: chosen before its orbit, which depends on its size.
Composition madeOf(double mass, bool mild, double warmth)
{
	const simrng::StreamScope random(simrng::Stream::Composition);
	return mild ? chooseHabitableComposition(simrng::engine())
		: chooseComposition(mass < ROCKYLIMIT ? ROCKY : TERRESTRIAL, mass, warmth, simrng::engine());
}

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
	plan.otherMassMax = rockyMassMax(starMass);
	plan.outerMassMax = star ? giantMassMax(starMass) : plan.otherMassMax; // no room for giants around a brown dwarf
	if (targetPlanets <= 0)
		return plan;

	// The belt, when there is room for one, and planets inside that.
	plan.hasAsteroidBelt = star && beltFits(model.habitableOrbit, plan.habitableMassMax, starMass, radius);

	// Hill-radius based spacing, even for the heaviest planets allowed by their mass ranges.
	const double innerLimit = std::max(1.9 * model.radius, ROCHE_MARGIN * worldSheddingLimit(starMass, EARTH_DENSITY));
	const auto orbitRatio = [starMass, spacing = hillSpacing(targetPlanets)](double massA, double massB)
	{
		const double c = std::min(spacing * std::cbrt((massA + massB) / (3.0 * starMass)) * 0.5, 0.92);
		return (1.0 + c) / (1.0 - c);
	};

	std::vector<double> innerOrbits;
	for (double orbit = model.habitableOrbit; ; )
	{
		orbit /= orbitRatio(plan.otherMassMax, innerOrbits.empty() ? plan.habitableMassMax : plan.otherMassMax);
		if (orbit < innerLimit)
			break;
		innerOrbits.push_back(orbit);
	}
	std::vector<double> outerOrbits;
	for (double orbit = model.habitableOrbit; static_cast<int>(outerOrbits.size()) < targetPlanets; )
	{
		orbit *= orbitRatio(plan.outerMassMax, outerOrbits.empty() ? plan.habitableMassMax : plan.outerMassMax);
		if (plan.hasAsteroidBelt ? !beltFits(orbit, plan.outerMassMax, starMass, radius) : orbit > radius)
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
			? radius / beltBeyond(1.0, plan.outerMassMax, starMass).outer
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
			outermost == plan.habitableOrbit ? plan.habitableMassMax : plan.outerMassMax, starMass);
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
		bool giant;
		double moonMass;	// 0: none. The two circle their common centre, which circles the star.
		double moonOrbit;
		double moonAngle;
		Composition made;	// not known() for a giant
		Composition moonMade;
		bool moonHabitable;
	};

	// Where such a moon circles a planet with this Hill radius, or 0 when there is no room for it.
	const auto moonOrbitOf = [](double moonMass, const Composition& moonMade, double planetMass, double planetRadius, double hill, double wanted)
	{
		const bool canBeTorn = RocheLimit::hasMinimumBreakupSize(moonMass);
		const double density = worldDensity(moonMade);
		const RocheLimit::Zones tides = RocheLimit::zones(1.0 / (canBeTorn ? density : EARTH_DENSITY), std::cbrt(planetMass), 0.0, false);
		const double shedding = ROCHE_MARGIN * tides.shedding;
		const double clearance = std::max(2.8 * (planetRadius + std::cbrt(moonMass) / density),
			canBeTorn ? std::max(shedding, WARMING_TIDES * tides.stretching) : shedding);
		const double orbit = std::max(wanted * hill, 1.02 * clearance);
		return orbit <= MOON_HILL_LIMIT * hill ? orbit : 0.0;
	};

	// Draw every planet first so the star can recoil against their total momentum.
	std::vector<GeneratedPlanet> planets;
	planets.reserve(plan.planetCount);
	const double baseAngle = uniform_random(0.0, 2.0 * PI);
	const double angleStep = plan.planetCount > 0 ? 2.0 * PI / plan.planetCount : 0.0;
	const bool star = bestMass >= GASGIANTLIMIT;
	double momentumX = 0.0;
	double momentumY = 0.0;
	double totalMass = bestMass;

	for (int i = 0; i < plan.planetCount; ++i)
	{
		const double orbit = plan.orbits[i];
		const bool habitable = std::abs(orbit - plan.habitableOrbit) <= 1e-6 * std::max(1.0, plan.habitableOrbit);
		double mass = habitable
			? uniform_random(HABITABLE_MASS_MIN, plan.habitableMassMax)
			: uniform_random(ASTEROID_LIMIT, plan.otherMassMax);
		bool giant = false;
		if (star && orbit > plan.habitableOrbit)
		{
			const simrng::StreamScope random(simrng::Stream::Composition);
			giant = uniform_random(0.0, 1.0) < GIANT_CHANCE;
			if (giant)
				mass = uniform_random(GIANT_PART, 1.0) * plan.outerMassMax;
		}
		const double angle = baseAngle + i * angleStep + uniform_random(-0.25, 0.25) * angleStep;

		// Moons: guaranteed for the habitable world, occasional small ones elsewhere.
		double moonMass = 0.0, moonOrbit = 0.0;
		const double warmth = (star ? HABITABLE_WARMTH : HABITABLE_WARMTH_DWARF) * plan.habitableOrbit / orbit;
		// The orbits are planned for worlds as dense as Earth. No larger one is there that tides would tear, or
		// heat when it is the habitable one: another is chosen.
		Composition made;
		for (int tries = 0; tries < 50 && !giant; ++tries)
		{
			made = madeOf(mass, habitable, warmth);
			const RocheLimit::Zones tides = RocheLimit::zones(1.0 / worldDensity(made), std::cbrt(bestMass), 0.0, false);
			if (orbit > 1.01 * tides.shedding && (!habitable || orbit > WARMING_TIDES * tides.stretching))
				break;
		}
		Composition moonMade;
		bool moonHabitable = false;
		const double radius = std::cbrt(mass) / (giant ? 0.3 : worldDensity(made));
		const double hill = orbit * std::cbrt(mass / (3.0 * bestMass));
		if (habitable && plan.hasMoon)
		{
			const double wanted = uniform_random(0.18, 0.28);
			moonMass = uniform_random(ASTEROID_LIMIT, std::min(MOON_PART * mass, WORLD_MOON_MAX));
			{
				const simrng::StreamScope random(simrng::Stream::Composition);
				moonHabitable = uniform_random(0.0, 1.0) < LIVING_MOON_CHANCE;
			}
			moonMade = madeOf(moonMass, moonHabitable, warmth);
			moonOrbit = moonOrbitOf(moonMass, moonMade, mass, radius, hill, wanted);
			if (moonOrbit <= 0.0)
			{
				moonMass = uniform_random(0.25, 1.2);
				moonHabitable = false;
				moonMade = madeOf(moonMass, false, warmth);
				moonOrbit = moonOrbitOf(moonMass, moonMade, mass, radius, hill, wanted);
			}
		}
		else if (!habitable && uniform_random(0.0, 1.0) < 0.55)
		{
			moonMass = uniform_random(0.03, std::min(0.8, 0.05 * mass));
			moonMade = madeOf(moonMass, false, warmth);
			moonOrbit = moonOrbitOf(moonMass, moonMade, mass, radius, hill, uniform_random(0.18, 0.28));
		}
		if (moonOrbit <= 0.0 || orbit + moonOrbit > plan.radius)
			moonMass = 0.0;

		const double pair = mass + moonMass;
		const double speed = std::sqrt(G * (bestMass + pair) / orbit);
		const double ux = -speed * std::sin(angle);
		const double uy = speed * std::cos(angle);
		planets.push_back({ orbit, mass, angle, ux, uy, habitable, giant, moonMass, moonOrbit, moonMass > 0.0 ? uniform_random(0.0, 2.0 * PI) : 0.0,
			made, moonMade, moonHabitable });
		momentumX += pair * ux;
		momentumY += pair * uy;
		totalMass += pair;
	}

	// The planets, moons, asteroids and dust all build on the star's velocity.
	const double starVx = velocity.x - momentumX / totalMass;
	const double starVy = velocity.y - momentumY / totalMass;

	Planet centre(bestMass, pos.x, pos.y, starVx, starVy);
	const double starThermalOutput = centre.emitsHeat() ? centre.giveThermalEnergy(1) : 0.0;
	const double thermalPerUnit = starThermalOutput * tempConstTwo / SBconst;

	addPlanet(std::move(centre));

	for (const auto& spec : planets)
	{
		const double part = spec.moonMass / (spec.mass + spec.moonMass); // the planet's share of the circling
		const double moonSpeed = spec.moonMass > 0.0 ? std::sqrt(G * (spec.mass + spec.moonMass) / spec.moonOrbit) : 0.0;
		const double moonX = spec.moonOrbit * std::cos(spec.moonAngle);	// from the planet
		const double moonY = spec.moonOrbit * std::sin(spec.moonAngle);
		const double moonVx = -moonSpeed * std::sin(spec.moonAngle);
		const double moonVy = moonSpeed * std::cos(spec.moonAngle);
		const double x = pos.x + spec.orbit * std::cos(spec.angle) - part * moonX;
		const double y = pos.y + spec.orbit * std::sin(spec.angle) - part * moonY;
		const double vx = starVx + spec.ux - part * moonVx;
		const double vy = starVy + spec.uy - part * moonVy;
		const double equilibriumTemp = thermalPerUnit / std::max(spec.orbit, 1.0);

		Planet planet(spec.mass, x, y, vx, vy);
		if (spec.giant)
			planet.setType(GASGIANT);
		if (spec.habitable)
			makeMild(planet, spec.made, equilibriumTemp);
		else
		{
			planet.setComposition(spec.made);
			planet.setTemp(equilibriumTemp + planet.fusionEnergy() / (planet.getRadius() * planet.getRadius() * SBconst));
		}
		addPlanet(std::move(planet));

		if (spec.moonMass <= 0.0)
			continue;

		Planet moon(spec.moonMass, x + moonX, y + moonY, vx + moonVx, vy + moonVy);
		moon.setTemp(equilibriumTemp);
		if (spec.moonHabitable)
			makeMild(moon, spec.moonMade, equilibriumTemp);
		else
			moon.setComposition(spec.moonMade);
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
		const double mass = uniform_random(0.003, 0.0099); // too light to disturb anything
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
