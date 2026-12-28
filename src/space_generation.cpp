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
	double temp;
	double minGoldi;
	double maxGoldi;
	double habitableOrbit;
	double thermalCoeff;
};

// Generated worlds start at least this much outside the shedding zone.
constexpr double ROCHE_MARGIN = 1.03;

// Shedding limit around a body of this mass for the rocky and terrestrial worlds of generated systems.
double worldSheddingLimit(double heavyMass)
{
	constexpr double worldDensity = 0.5; // see CelestialBody::updateVisualProperties
	return RocheLimit::zones(1.0 / worldDensity, std::cbrt(heavyMass), 0.0, false).shedding;
}

GeneratedStarModel generatedStarModel(double mass)
{
	mass = std::clamp(mass, GASGIANTLIMIT, STARLIMIT * 0.9);
	const double t = std::clamp((mass - GASGIANTLIMIT) / (STARLIMIT - GASGIANTLIMIT), 0.0, 1.0);
	const double temp = TEMP_STAR_LOW + t * t * (TEMP_STAR_HIGH - TEMP_STAR_LOW);
	const double density = 0.2 + (0.1 - 0.2) * t;
	const double radius = std::cbrt(mass) / density;
	const double thermalCoeff = tempConstTwo * radius * radius * temp;
	const double habitableBaseTemp = static_cast<double>(LIFE_PREFERRED_TEMP) /
		(1.0 + greenHouseEffectMult * static_cast<double>(LIFE_PREFERRED_ATMO));
	return {
		radius,
		temp,
		thermalCoeff / inner_goldi_temp,
		thermalCoeff / outer_goldi_temp,
		thermalCoeff / habitableBaseTemp,
		thermalCoeff
	};
}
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

	Planet centerP(centermass, pos.x, pos.y, velocity.x, velocity.y);

	set_ambient_temperature(centerP);
	addPlanet(std::move(centerP));

	for (int i = 0; i < antall; i++, angle += delta_angle)
	{
		double mass = uniform_random(0.6*totmass /antall, 1.4*totmass /antall);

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

Space::StableSystemPlan Space::planStableSystem(double starMassHint, int requestedPlanets, double systemRadius)
{
	StableSystemPlan plan;
	const int targetPlanets = std::clamp(requestedPlanets, 0, 6);

	double starMass = std::clamp(starMassHint, GASGIANTLIMIT, STARLIMIT * 0.9);
	GeneratedStarModel star = generatedStarModel(starMass);

	// Shrink the star until the habitable orbit fits comfortably inside the dragged circle.
	const double safeRadius = std::max(systemRadius, 1.0);
	for (int attempt = 0; attempt < 12 && star.habitableOrbit > safeRadius * 0.4; ++attempt)
	{
		const double nextMass = std::max(starMass * 0.7, GASGIANTLIMIT);
		if (nextMass == starMass)
			break;
		starMass = nextMass;
		star = generatedStarModel(starMass);
	}

	plan.starMass = starMass;
	plan.starRadius = star.radius;
	plan.habitableOrbit = star.habitableOrbit;
	plan.thermalCoeff = star.thermalCoeff;
	plan.habitableMassMax = std::clamp(0.035 * starMass, 22.0, 55.0);
	plan.otherMassMax = std::clamp(0.003 * starMass, 1.8, 8.0);
	if (targetPlanets <= 0)
		return plan;

	// Hill-radius based spacing: adjacent orbits stay at least ~4.2 mutual Hill radii
	// apart even for the heaviest planets allowed by their mass ranges.
	const double innerLimit = std::max(2.8 * star.radius, ROCHE_MARGIN * worldSheddingLimit(starMass));
	const double outerLimit = std::max(safeRadius * 1.25, star.habitableOrbit * 1.05);
	constexpr double hillSpacing = 4.2;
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
	for (double orbit = star.habitableOrbit; ; )
	{
		orbit /= innerOrbits.empty() ? firstStep : nextStep;
		if (orbit < innerLimit)
			break;
		innerOrbits.push_back(orbit);
	}
	std::vector<double> outerOrbits;
	for (double orbit = star.habitableOrbit; ; )
	{
		orbit *= outerOrbits.empty() ? firstStep : nextStep;
		if (orbit > outerLimit)
			break;
		outerOrbits.push_back(orbit);
	}

	plan.orbits.push_back(star.habitableOrbit);
	size_t innerIndex = 0;
	size_t outerIndex = 0;
	bool takeInner = true;
	while (static_cast<int>(plan.orbits.size()) < targetPlanets &&
		(innerIndex < innerOrbits.size() || outerIndex < outerOrbits.size()))
	{
		if (takeInner && innerIndex < innerOrbits.size())
			plan.orbits.push_back(innerOrbits[innerIndex++]);
		else if (outerIndex < outerOrbits.size())
			plan.orbits.push_back(outerOrbits[outerIndex++]);
		else if (innerIndex < innerOrbits.size())
			plan.orbits.push_back(innerOrbits[innerIndex++]);
		takeInner = !takeInner;
	}

	std::sort(plan.orbits.begin(), plan.orbits.end());
	plan.planetCount = static_cast<int>(plan.orbits.size());
	plan.hasMoon = true;
	plan.hasAsteroidBelt = true;
	return plan;
}

void Space::generateStableSystem(double starMass, int numPlanets, double systemRadius, sf::Vector2f pos, sf::Vector2f velocity)
{
	const StableSystemPlan plan = planStableSystem(starMass, numPlanets, systemRadius);
	const double bestMass = plan.starMass;
	if (bestMass <= 0.0)
		return;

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

	if (plan.planetCount <= 0)
		return;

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
			spawnMoon = true;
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
		if (moonOrbit > 0.33 * parentHill)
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

	// Asteroid belt + dust: placed beyond the outermost planet, avoiding low-order
	// resonances when the outermost planet is massive relative to the star.
	const GeneratedPlanet& outermost = planets.back();
	const double outerHill = outermost.orbit * std::cbrt(outermost.mass / (3.0 * bestMass));
	double beltMin = outermost.orbit + 3.5 * outerHill;
	if (outermost.mass > 0.005 * bestMass)
		beltMin = std::max(beltMin, 2.12 * outermost.orbit);
	else
		beltMin = std::max(beltMin, 1.32 * outermost.orbit);
	const double beltMax = std::max(outermost.orbit * 1.45, beltMin * 1.32);
	const double beltCenter = std::sqrt(beltMin * beltMax);
	const double halfLogWidth = std::min(0.18, 0.42 * std::log(beltMax / beltMin));
	const double beltInner = beltCenter * std::exp(-halfLogWidth);
	const double beltOuter = beltCenter * std::exp(halfLogWidth);

	constexpr int asteroidCount = 24;
	for (int i = 0; i < asteroidCount; ++i)
	{
		const double orbit = uniform_random(beltInner, beltOuter);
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
		const double orbit = uniform_random(beltInner, beltOuter);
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
