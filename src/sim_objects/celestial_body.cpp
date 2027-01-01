#include "celestial_body.h"
#include "../HeatSim.h"
#include "../roche_limit.h"
#include "../rng.h"

#include <complex>
#include <sstream>

namespace {
	// Linear interpolation helper
	double interpolate(double low_val, double high_val, double mass, double low_mass, double high_mass)
	{
		double t = std::clamp((mass - low_mass) / (high_mass - low_mass), 0.0, 1.0);
		return low_val + t * (high_val - low_val);
	}

	// Spectral class display name for STAR type based on mass
	std::string getStarSpectralName(double mass)
	{
		const double range = STARLIMIT - GASGIANTLIMIT;
		const double t = (mass - GASGIANTLIMIT) / range; // 0.0 to 1.0
		if (t < 1.0 / 6.0) return "Red dwarf";
		if (t < 2.0 / 6.0) return "Orange dwarf";
		if (t < 3.0 / 6.0) return "Yellow dwarf";
		if (t < 4.0 / 6.0) return "White star";
		if (t < 5.0 / 6.0) return "Blue giant";
		return "Blue supergiant";
	}

	// Continuous fusion energy for STAR type
	// Back-computed from target equilibrium temperatures (T = fusion / (SBconst * r²))
	double calculateStarFusionEnergy(double mass)
	{
		double t = std::clamp((mass - GASGIANTLIMIT) / (STARLIMIT - GASGIANTLIMIT), 0.0, 1.0);
		double curved_t = t * t; // quadratic: realistic slow rise for cool stars, steep rise for hot stars
		double target_temp = TEMP_STAR_LOW + curved_t * (TEMP_STAR_HIGH - TEMP_STAR_LOW);
		double dens = interpolate(0.2, 0.1, mass, GASGIANTLIMIT, STARLIMIT);
		double r = std::cbrt(mass) / dens;
		return target_temp * SBconst * r * r;
	}
}

CelestialBody::CelestialBody(double m, double xx, double yy, double xvv, double yvv)
	: SimObject({static_cast<float>(xx), static_cast<float>(yy)}, {static_cast<float>(xvv), static_cast<float>(yvv)})
{
	setMass(m);

	randBrightness = modernRandomWithLimits(-30, +30);
	updateRadiAndType();

	initializeFuel();
	updateRadiAndType(); // recalculate with correct fuel fraction

	// Set steady-state temperature: cooling = fusion → SBconst * r² * T = fusionEnergy()
	double fe = fusionEnergy();
	if (fe > 0.0 && radius > 0.0)
		setTemp(fe / (SBconst * radius * radius));

	numBands = modernRandomWithLimits(minAtmoLayer, maxAtmoLayer);
	for (int i = 0; i < numBands; i++)
		bandBrightness[i] = static_cast<std::int8_t>(modernRandomWithLimits(-brightnessVariance, brightnessVariance));
}

double CelestialBody::getDist(const CelestialBody& forcer) const noexcept
{
	const auto& otherPos = forcer.getPosition();
	return sqrt(
		(otherPos.x - position.x) * (otherPos.x - position.x) + (otherPos.y - position.y) * (otherPos.y - position.y));
}

std::string CelestialBody::getTypeString(BodyType type) noexcept
{
	switch (type)
	{
	case ROCKY: return "Rocky";
	case TERRESTRIAL: return "Terrestrial";
	case GASGIANT: return "Gas giant";
	case BROWNDWARF: return "Brown dwarf";
	case STAR: return "Star";
	case WHITEDWARF: return "White dwarf";
	case NEUTRONSTAR: return "Neutron star";
	case BLACKHOLE: return "Black hole";
	default: return "Unknown";
	}
}

std::string CelestialBody::getDisplayName() const noexcept
{
	switch (planetType)
	{
	case BROWNDWARF:
		return "Brown dwarf";
	case STAR:
		if (fuelFraction() < GIANT_PHASE_BEGIN)
		{
			if (getMass() > (GASGIANTLIMIT + STARLIMIT) / 2.0) return "Supergiant";
			return "Giant star";
		}
		return getStarSpectralName(getMass());
	case WHITEDWARF:
		return "White dwarf";
	case NEUTRONSTAR:
		if (subType == PULSAR) return "Pulsar";
		if (subType == MAGNETAR) return "Magnetar";
		return "Neutron star";
	case BLACKHOLE:
		if (getMass() > STARLIMIT * 2.5) return "Supermassive black hole";
		return "Black hole";
	default:	// a world: its kind is told by shownName
		return getTypeString(planetType);
	}
}

std::string CelestialBody::getObjectDescription() const
{
	// One plain sentence for every name of getDisplayName() that is not a world (those: shownText). Plain ASCII.
	const std::string displayName = getDisplayName();

	if (displayName == "Brown dwarf")
		return "A failed star that glows until its little fuel is gone.";
	if (displayName == "Red dwarf")
		return "A small, cool star that burns its fuel slowly.";
	if (displayName == "Orange dwarf")
		return "A stable, medium-cool star with a long and steady life.";
	if (displayName == "Yellow dwarf")
		return "A warm star that shines steadily.";
	if (displayName == "White star")
		return "A hot, bright and heavy star.";
	if (displayName == "Blue giant")
		return "A massive hot star that burns fuel fast and dies young.";
	if (displayName == "Blue supergiant")
		return "An enormous star, so bright that its fuel does not last long.";
	if (displayName == "Giant star")
		return "An old star that swells as its fuel runs low.";
	if (displayName == "Supergiant")
		return "An enormous old star near its end.";
	if (displayName == "White dwarf")
		return "A dense, hot ball of crushed matter that slowly cools.";
	if (displayName == "Pulsar")
		return "A small, dense star that spins and sweeps two beams through space.";
	if (displayName == "Magnetar")
		return "A compact star with an extraordinarily powerful magnetic field.";
	if (displayName == "Neutron star")
		return "The ultra-dense collapsed core of a massive star.";
	if (displayName == "Supermassive black hole")
		return "An enormous black hole. Not even light escapes it.";
	if (displayName == "Black hole")
		return "A region so dense that not even light can escape its gravity.";
	return "";
}

const std::string& CelestialBody::getName() const noexcept
{
	return name;
}

void CelestialBody::giveID(int i) noexcept
{
	id = i;
}

bool CelestialBody::emitsHeat() const noexcept
{
	switch (getType())
	{
	case BROWNDWARF:
	case STAR:
	case WHITEDWARF:
	case NEUTRONSTAR:
	case BLACKHOLE:
		return true;
	default:
		// Warm/large worlds radiate too: luminosity scales with r^2 * T, so a
		// warm gas giant or heated terrestrial world contributes to the shared
		// heat field (and thus Temperature/Habitability layers and particle heat)
		// while cold small worlds contribute negligibly. Zero-temp worlds emit nothing.
		return getTemp() > 0.0 && getRadius() > 0.0;
	}
}

bool CelestialBody::isAnyStarType() const noexcept
{
	switch (planetType)
	{
	case STAR:
	case BROWNDWARF:
		return true;
	default:
		return false;
	}
}

bool CelestialBody::isCompactRemnant() const noexcept
{
	switch (planetType)
	{
	case WHITEDWARF:
	case NEUTRONSTAR:
	case BLACKHOLE:
		return true;
	default:
		return false;
	}
}

void CelestialBody::setType(BodyType t) noexcept
{
	planetType = t;
	// Keep density and radius consistent with the assigned type. Callers such as
	// save loading and UDP type overrides set the type directly without going
	// through updateRadiAndType(), and remnants need their compact-remnant
	// density for cooling, luminosity and habitable-zone calculations.
	updateDensity();
	updateRadius();
}

std::string CelestialBody::getFlavorTextLife(const std::string& where) const
{
	std::string baseText = "";
	if (life.getTypeEnum() >= 4 && !life.getCivName().empty())
	{
		baseText = "The " + life.getCivName() + ".\n";
		if (!life.getDesc().empty())
			baseText += life.getDesc() + " " + where + ". ";
	}

	switch (static_cast<int>(life.getTypeEnum()))
	{
	case 4:
		return baseText + "The organisms have developed intelligence and are banding together in groups. Often using simple technology.";
	case 5:
		return baseText + "The organisms are now the dominant species on the planet. They have created advanced technology and culture.";
	case 6:
		return baseText + "The organisms' technology has enabled them to spread to other planets. Only a truly devastating event can end their civilization now.";
	case 7:
		return baseText + "An outpost made by the organisms. With time it will grow into a fully capable part of the civilization.";
	default:
		return "";
	}
}

sf::Color CelestialBody::getStarCol() const noexcept
{
	return heat_color(getTemp());
}

double CelestialBody::fuelPerMass() const noexcept
{
	if (planetType == STAR)
		return INITIAL_FUEL_PER_MASS;
	if (planetType == BROWNDWARF)
		return INITIAL_FUEL_PER_MASS * BROWNDWARF_FUEL_FRACTION;
	return 0.0;
}

double CelestialBody::maxFuel() const noexcept
{
	return getMass() * fuelPerMass();
}

bool CelestialBody::hasStellarInterior() const noexcept
{
	// A little fuel can also come from a star that was torn apart nearby.
	return planetType == STAR || planetType == BROWNDWARF || (planetType <= GASGIANT && fuel > 0.1 * getMass());
}

double CelestialBody::fuelFraction() const noexcept
{
	const double mf = maxFuel();
	return (mf > 0.0) ? fuel / mf : 1.0;
}

void CelestialBody::initializeFuel() noexcept
{
	// Set fuel based on current mass range
	double m = burnable();
	double expectedFuel = 0.0;
	if (m >= GASGIANTLIMIT)
		expectedFuel = m * INITIAL_FUEL_PER_MASS;
	else if (m >= BROWNDWARFLIMIT)
		expectedFuel = m * INITIAL_FUEL_PER_MASS * BROWNDWARF_FUEL_FRACTION;

	// Only set fuel if it would increase (don't reset a star that's already burning)
	if (expectedFuel > fuel)
		fuel = expectedFuel;
}

// Up to a full tank. What is in there already stays, also when it is more: a star that became a brown dwarf.
void CelestialBody::refuel(double added) noexcept
{
	if (added <= 0.0)
		return;
	fuel = std::max(fuel, std::min(fuel + added, maxFuel()));
	updateDensity(); // a giant shrinks
	updateRadius();
}

double CelestialBody::burnable() const noexcept
{
	return !isCompactRemnant() && (isAnyStarType() || isGasRich(getMass(), state.made)) ? getMass() : 0.0;
}

void CelestialBody::ignite(double burnableBefore) noexcept
{
	for (const double limit : { BROWNDWARFLIMIT, GASGIANTLIMIT })
		if (burnableBefore < limit && burnable() >= limit)
		{
			initializeFuel();
			updateRadiAndType();
		}
}

double CelestialBody::fusionEnergy() const noexcept
{
	switch (planetType)
	{
	case STAR:
		{
		double base = calculateStarFusionEnergy(getMass());
		double ff = fuelFraction();
		if (ff < GIANT_PHASE_BEGIN)
		{
			double t = std::clamp((GIANT_PHASE_BEGIN - ff) / (GIANT_PHASE_BEGIN - GIANT_PHASE_END), 0.0, 1.0);
			double boost = 1.0 + t * t * GIANT_PHASE_FUSION_BOOST;
			return base * boost;
		}
		return base;
		}
	case BROWNDWARF:
		return HEAT_BROWNDWARF_MULT * getMass();
	default:
		return 0;
	}
}

double CelestialBody::thermalEnergy() const noexcept
{
	return tEnergy;
}

void CelestialBody::coolDown(double t) noexcept
{
	// Thermal radiation loss (Stefan-Boltzmann law)
	double cooling = calculate_cooling(getTemp(), radius, t);

	// Compact remnants (white dwarfs and neutron stars, including pulsar and
	// magnetar subtypes which share the NEUTRONSTAR type) have a much larger
	// heat reservoir than the toy single-temperature capacity. Slow their
	// radiative cooling by REMNANT_COOLING_SLOWDOWN so T(t) = T0 * exp(-t/tau)
	// has an hours-long time constant (WD600 ~18.1 h, NS600 ~22.3 h at timestep 10)
	// instead of freezing worlds within minutes. No artificial temperature
	// floor is applied: the remnant keeps cooling and its habitable zone
	// shrinks slowly with it. Stars, brown dwarfs and planets are unchanged.
	if (planetType == WHITEDWARF || planetType == NEUTRONSTAR)
		cooling /= REMNANT_COOLING_SLOWDOWN;

	tEnergy -= cooling;
	
	// Add energy from fusion
	tEnergy += t * fusionEnergy();
	clampTemperature();
}

void CelestialBody::absorbHeat(double e, double t) noexcept
{
	if (isWorld() && state.made.known())
	{
		e *= PlanetRules::throughClouds(clouds);
		e += t * SBconst * radius * radius * coreWarmth;
		e *= 1 + greenhouse;
	}
	tEnergy += e;
	clampTemperature();
}

double CelestialBody::giveThermalEnergy(int t) const noexcept
{
	return t * (SBconst * (radius * radius * getTemp()));
}

void CelestialBody::update(double timestep)
{
	update_planet_sim(timestep, true);
}

void CelestialBody::update_planet_sim(double timestep, bool heat_enabled, double fuelBurnRate, double lifeRate)
{
	age += timestep;

	// Burn fusion fuel
	if (hasFuel())
	{
		fuel -= timestep * fusionEnergy() * BASE_FUEL_BURN_RATE * fuelBurnRate;
		if (fuel < 0.0)
			fuel = 0.0;
		updateDensity();
		updateRadius();
	}

	// Brown dwarf fuel depleted — mass ladder reclassifies as gas giant
	if (planetType == BROWNDWARF && fuel <= 0.0)
		updateRadiAndType(shedding_to >= 0);

	if (heat_enabled)
		coolDown(timestep);
	updatePlanet(timestep, heat_enabled, lifeRate);
}

PlanetState CelestialBody::getPlanet() const
{
	PlanetState planet = state;
	planet.mass = getMass();
	planet.surface = getTemp();
	return planet;
}

void CelestialBody::setPlanet(const PlanetState& planet) noexcept
{
	state = planet;
	seaFloor = 0.0; // the next update finds the sea
	updateSize();
	updateDerived();
}

void CelestialBody::remake(const PlanetState& planet) noexcept
{
	const double before = burnable();
	const bool wasStar = isAnyStarType();
	setPlanet(planet);
	if (isCompactRemnant())
		return;
	updateRadiAndType();
	ignite(before);
	if (const double heat = fusionEnergy(); heat > 0.0 && !wasStar)
		setTemp(heat / (SBconst * radius * radius)); // shines at once, as a placed one
	updateDerived();
}

void CelestialBody::giveMass(double m) noexcept
{
	const double before = burnable(), temp = getTemp();
	setMass(m);
	setTemp(temp);
	updateRadiAndType();
	ignite(before);
	if (const double heat = fusionEnergy(); heat > 0.0)
		setTemp(heat / (SBconst * radius * radius)); // shines at once, as a placed one
	updateDerived();
}

void CelestialBody::setSeaFloor(double cover) noexcept
{
	seaFloor = isWorld() && state.made.known() ? std::max(cover, PlanetRules::seaLevel(getPlanet())) : 0.0;
	scenery.floor = seaFloor;
}

// Only a look: what a sea leaves behind is bare until life on land has spread over it, from the old shore inwards.
void CelestialBody::coverSeaFloor(double timestep, double lifeRate) noexcept
{
	const double covered = timestep * lifeRate * PlanetRules::landCover(state) / SEA_FLOOR_COVER_TIME;
	seaFloor = std::max(seaFloor - covered, PlanetRules::seaLevel(state));
}

void CelestialBody::updateDerived() noexcept
{
	life.setDormant(getMass() < ASTEROID_LIMIT);
	if (!isWorld() || !state.made.known())
	{
		worldClass = WorldClass::None;
		greenhouse = coreWarmth = 0.0;
		clouds = {};
		hasScenery = false;
		return;
	}
	state.mass = getMass();
	state.surface = getTemp();
	worldClass = PlanetRules::kindOf(state, worldClass, getStarWarmth(), planetType == GASGIANT);
	greenhouse = PlanetRules::greenhouseOf(state);
	coreWarmth = PlanetRules::coreWarmth(state);
	clouds = PlanetRules::cloudsOf(state);
	hasScenery = state.mass >= ASTEROID_LIMIT && !PlanetRules::isGasWorld(state);
	if (hasScenery)
		scenery = PlanetRules::sceneryOf(state, clouds, seaFloor);
}

void CelestialBody::setAtmosphere(double kPa) noexcept
{
	auto& air = state.made.air;
	const double now = state.made.pressure();
	if (!(kPa > 0.0))
		air = {};
	else if (now > 0.0)
		for (double& gas : air) gas *= kPa / now;
	else
	{
		air[Composition::N2] = 0.8 * kPa;
		air[Composition::CO2] = 0.2 * kPa;
	}
	updateDerived();
}

bool CelestialBody::canDisintegrate(double curr_time) const noexcept
{
	if (canTidallyDisrupt())
		return false;

	if (!RocheLimit::hasMinimumBreakupSize(getMass()))
		return false;

	if (!ignore_ids.empty())
		return false;

	return true;
}

void CelestialBody::setDisintegrationGraceTime(double grace_time, double curr_time) noexcept
{
	disintegrate_grace_end_time = curr_time + grace_time;
}

bool CelestialBody::disintegrationGraceTimeIsActive(double curr_time) const noexcept
{
	return curr_time < disintegrate_grace_end_time;
}

bool CelestialBody::disintegrationGraceTimeOver(double curr_time) const noexcept
{
	return curr_time >= disintegrate_grace_end_time;
}

void CelestialBody::registerIgnoredId(int ignored_id)
{
	// In order, so that looking one up is quick: the pieces of a star are asked about each other in every update.
	const auto place = std::lower_bound(ignore_ids.begin(), ignore_ids.end(), ignored_id);
	if (place == ignore_ids.end() || *place != ignored_id)
		ignore_ids.insert(place, ignored_id);
}

bool CelestialBody::isIgnoring(int check_id) const noexcept
{
	return std::binary_search(ignore_ids.begin(), ignore_ids.end(), check_id);
}

bool CelestialBody::becomeAbsorbedBy(CelestialBody& absorbing_planet)
{
	markForRemoval();
	const double before = absorbing_planet.burnable();
	// Its gas is new fuel for what burns. A star or brown dwarf brings the fuel it has left instead (collision).
	const double gas = hasStellarInterior() ? 0.0 : getMass() * state.made.body[Composition::GAS];
	const double newFuel = gas * absorbing_planet.fuelPerMass();
	const bool broughtLife = absorbing_planet.collision(*this);
	absorbing_planet.incMass(getMass());
	absorbing_planet.ignite(before);
	absorbing_planet.refuel(newFuel);
	return broughtLife;
}

void CelestialBody::updateRadiAndType(bool shedding) noexcept
{
	const auto prevType = planetType;
	const double prevDensity = density;
	if (isCompactRemnant())
	{
		// Compact remnants keep their type; only NS→BH transition
		if (planetType == NEUTRONSTAR && getMass() > TOV_LIMIT)
			planetType = BLACKHOLE;
	}
	else
	{
		updateMainSequenceType(shedding);
		if (planetType == WHITEDWARF) // as hot as every new one; what it was made of and its life are gone
		{
			state = {};
			life.setLifeLevel(NONE);
			life.setBiomass(0);
			fuel = 0.0;
			swelling = 1.0;
			setTemp(INITIAL_TEMP_WHITEDWARF);
			updateDerived();
		}
	}

	// A shedding body does not shrink at once when it becomes a denser type, nor a cloud that is heavy enough to pull
	// itself together, and what becomes a cloud puffs up slowly.
	if (cloud != isCloud() && !isCompactRemnant() && !isAnyStarType())
	{
		swelling = 1.0;
		updateDensity();
		swelling = density / prevDensity;
	}
	else if (prevType != planetType && !isCompactRemnant() && (shedding || swelling != 1.0))
	{
		swelling = 1.0;
		updateDensity();
		swelling = std::max(density / prevDensity, 1.0);
	}
	updateDensity();
	updateRadius();
}

void CelestialBody::initializeRemnantTemperature(bool force) noexcept
{
	// force=true seeds remnants created via type overrides (e.g. UDP ADD with
	// a mass that initially classified as STAR or BROWNDWARF, where getTemp()
	// is already non-zero); force=false only fills uninitialised (near-zero)
	// temperatures and preserves cooled states loaded from saves.
	if (planetType == WHITEDWARF && (force || getTemp() < 1.0))
		setTemp(INITIAL_TEMP_WHITEDWARF);
	else if (planetType == NEUTRONSTAR && (force || getTemp() < 1.0))
		setTemp(INITIAL_TEMP_NEUTRONSTAR);
}

void CelestialBody::updateMainSequenceType(bool shedding) noexcept
{
	planetType = typeOf(getMass(), state.made, planetType, fuel > 0.0, shedding);
}

void CelestialBody::updateDensity() noexcept
{
	switch (planetType)
	{
	case ROCKY:
	case TERRESTRIAL:
		density = smallDensity(getMass(), state.made);
		break;
	case GASGIANT:
		density = 0.3;
		break;
	case BROWNDWARF:
		density = DENSITY_BROWNDWARF;
		break;
	case STAR:
		{
		double baseDensity = interpolate(0.2, 0.1, getMass(), GASGIANTLIMIT, STARLIMIT);
		double ff = fuelFraction();
		if (ff < GIANT_PHASE_BEGIN)
		{
			// Star expands as fuel depletes — quadratic curve for gradual start
			double t = std::clamp((GIANT_PHASE_BEGIN - ff) / (GIANT_PHASE_BEGIN - GIANT_PHASE_END), 0.0, 1.0);
			double expansion = t * t; // slow start, accelerates toward end
			double giantDensity = interpolate(DENSITY_STAR_GIANT, DENSITY_STAR_SUPERGIANT, getMass(), GASGIANTLIMIT, STARLIMIT);
			baseDensity = baseDensity + expansion * (giantDensity - baseDensity);
		}
		density = baseDensity;
		break;
		}
	case WHITEDWARF:
		density = DENSITY_WHITEDWARF;
		break;
	case NEUTRONSTAR:
		density = DENSITY_NEUTRONSTAR;
		break;
	case BLACKHOLE:
		density = INFINITY;
		break;
	}
	cloud = isCloud();
	density /= swelling;
}

void CelestialBody::updateRadius() noexcept
{
	if (planetType == BLACKHOLE)
	{
		// Schwarzschild radius
		radius = 2 * getMass() * G / (SPEED_OF_LIGHT * SPEED_OF_LIGHT);
		radius *= 3e16;
	}
	else
	{
		radius = cbrt(getMass()) / density;
	}
}

void CelestialBody::updateSize() noexcept
{
	if (planetType > TERRESTRIAL)
		return;
	updateDensity();
	updateRadius();
}

void CelestialBody::incMass(double m) noexcept
{
	const auto prevType = planetType;
	setMass(getMass() + m);
	updateRadiAndType();
	if (prevType != planetType)
		initializeFuel();
}

// To tides, with its share of heat and fuel. Unlike incMass it never refuels: a dying star
// that sheds down to a brown dwarf stays a dying star.
void CelestialBody::loseMass(double m) noexcept
{
	const double share = m / getMass();
	setMass(getMass() - m);
	tEnergy -= tEnergy * share;
	fuel -= fuel * share;
	updateRadiAndType(true);
}

// Takes mass out of the body and returns it as a body of its own.
CelestialBody CelestialBody::splitOff(double m)
{
	CelestialBody part(*this);
	const double share = m / getMass();
	part.state.made = takeOuter(state.made, getMass(), m);
	part.state.core = getTemp(); // the hot core stays
	part.state.life = {};
	if (isWorld())
	{
		part.state.made.air = state.made.air; // the heavy body gets some of it
		if (PlanetRules::isGasWorld(state))
			PlanetRules::loseAir(state, share);
		else
			for (auto* air : { &state.made.air, &scenery.air }) // what tides take is not seen later
				for (double& gas : *air) gas *= RocheLimit::keptAir(share);
	}
	part.setMass(m);
	part.tEnergy *= share;
	part.fuel *= share;

	loseMass(m);
	return part;
}

CelestialBody CelestialBody::splitEvenly(double m)
{
	CelestialBody part(*this);
	const double share = m / getMass();
	part.state.life = {};
	part.setMass(m);
	part.tEnergy *= share;
	part.fuel *= share;
	loseMass(m);
	return part;
}

// The shape moves towards the present tide: stretch in the direction towards. turn_rate is
// how fast that direction turns; the shape turns along, so that it does not lag on an orbit.
void CelestialBody::followTide(double stretch, sf::Vector2f towards, double turn_rate, double timestep) noexcept
{
	if (stretch <= 0.0 && tidal_stretch <= 0.0)
		return;

	// Both tips are alike: with doubled angles a half turn is no change, and between two
	// directions at right angles the body becomes round first.
	const auto shape = std::polar(tidal_stretch, 2.0 * (tidal_angle + turn_rate * timestep));
	const auto tide = std::polar(stretch, 2.0 * std::atan2(towards.y, towards.x));
	const auto now = RocheLimit::eased(shape, tide, timestep, RocheLimit::STRETCH_TIME);
	tidal_stretch = std::abs(now);
	tidal_angle = std::arg(now) / 2.0;
	if (stretch <= 0.0 && tidal_stretch < 1e-4)
		tidal_stretch = 0.0; // round again
}

void CelestialBody::startDense() noexcept
{
	swelling = smallDensity(getMass(), state.made) / worldDensity(state.made);
	updateDensity();
	updateRadius();
}

// Shrinks to the normal size after shedding, or puffs up to that of a cloud.
void CelestialBody::settle(double timestep) noexcept
{
	if (swelling == 1.0)
		return;
	swelling = RocheLimit::eased(swelling, 1.0, timestep, swelling < 1.0 ? RocheLimit::PUFFING_TIME : RocheLimit::SETTLING_TIME);
	if (std::abs(swelling - 1.0) < 1e-4)
		swelling = 1.0;
	updateDensity();
	updateRadius();
}

bool CelestialBody::collision(const CelestialBody& p)
{
	// Conservation of momentum
	velocity.x = (getMass() * velocity.x + p.getMass() * p.getVelocity().x) / (getMass() + p.getMass());
	velocity.y = (getMass() * velocity.y + p.getMass() * p.getVelocity().y) / (getMass() + p.getMass());

	// Calculate kinetic energy converted to heat
	const auto dXV = velocity.x - p.getVelocity().x;
	const auto dYV = velocity.y - p.getVelocity().y;
	increaseThermalEnergy(COLLISION_HEAT_MULTIPLIER * ((dXV * dXV + dYV * dYV) * p.getMass()));

	// Transfer thermal energy from the colliding planet
	// We use mass ratio to determine how much thermal energy is transferred
	const double mass_ratio = p.getMass() / (getMass() + p.getMass());
	increaseThermalEnergy(p.thermalEnergy() * mass_ratio);

	// Conservation of fuel
	fuel += p.fuel;
	piece = piece && p.piece;

	if (isWorld() && state.made.known() && p.state.made.known())
	{
		// Mass and surface temperature are done above and in incMass.
		const double heating = COLLISION_HEAT_MULTIPLIER * (dXV * dXV + dYV * dYV) * mass_ratio;
		return PlanetRules::strike(state, p.state, mass_ratio, heating);
	}
	if (!isCompactRemnant())
		state.made = mixed(state.made, getMass(), p.state.made, p.getMass());
	return false;
}

// The planet lives: core, air, seas and life. No random numbers: runs on several threads. The surface has already been warmed by
// absorbHeat and cooled by coolDown. Without heat transport the planet stands still, and only life goes on.
void CelestialBody::updatePlanet(double timestep, bool heat_enabled, double lifeRate)
{
	if (!isWorld() || !state.made.known())
	{
		state.life = {};
		seaFloor = 0.0;
		updateDerived();
		return;
	}

	state.mass = getMass();
	state.surface = getTemp();
	const double starWarmth = getStarWarmth(), volume = volumeOf(state.made);
	if (heat_enabled)
		PlanetRules::updateInside(state, starWarmth, timestep, getStarlight(), lifeRate);
	else
		PlanetRules::updateLife(state, starWarmth, timestep, getStarlight(), lifeRate);
	if (volumeOf(state.made) != volume) // a sea is lost
		updateSize();
	coverSeaFloor(timestep, lifeRate);
	const bool seen = hasScenery;
	const PlanetRules::Scenery before = scenery;
	updateDerived();
	if (seen && hasScenery) // an impact heats all of it at once
	{
		const double hot = std::clamp((state.surface - SCENERY_HOT_FROM) / (SCENERY_HOT - SCENERY_HOT_FROM), 0.0, 1.0);
		const double time = SCENERY_TIME * std::pow(SCENERY_HOT_SHARE, hot * hot * (3.0 - 2.0 * hot));
		scenery = PlanetRules::towards(before, scenery, 1.0 - std::exp(-timestep / time));
	}
}

// After updatePlanet: what lives there as one level, and its people.
void CelestialBody::updatePeople(double timestep, double lifeRate)
{
	supportedBiomass = 0;
	if (!isWorld() || !state.made.known())
	{
		life.setLifeLevel(NONE);
		life.setBiomass(0);
		return;
	}
	if (planetType == GASGIANT && life.hasCivilization())
		life.endCivilization(); // nothing to stand on
	Homeland home;
	home.level = naturalLevel();
	home.land = state.life[LAND];
	home.biomass = BIOMASS_FULL * home.land / 3.0;
	home.wait = PlanetRules::peopleWait(state.form);
	if (life.hasCivilization())
	{
		// Nothing lives on the land of an asteroid, but life in its ground feeds people as the land of a world would
		PlanetState feeds = state;
		if (feeds.mass < ASTEROID_LIMIT)
		{
			feeds.mass = ASTEROID_LIMIT;
			if (feeds.life[GROUND] >= PlanetRules::SINGLE)
				feeds.life[LAND] = 3.0;
		}
		home.supported = supportedBiomass = BIOMASS_FULL * std::min(feeds.life[LAND], PlanetRules::lifeLimits(feeds, getStarWarmth())[LAND]) / 3.0;
	}
	else
		supportedBiomass = home.biomass;
	life.setGravity(getMass(), radius);
	life.update(home, timestep, radius, lifeRate);
}

// Of the most advanced life in any place. A limit has to be passed by 10% to change the level.
int CelestialBody::naturalLevel() const noexcept
{
	const double most = *std::max_element(state.life.begin(), state.life.end());
	const int before = life.getNaturalLevel();
	int level = 0;
	const double limits[] = { PlanetRules::SINGLE, PlanetRules::MULTI, PlanetRules::LARGE };
	for (int i = 0; i < 3; ++i)
		if (most > limits[i] * (before > i ? 0.9 : 1.1))
			level = i + 1;
	return level;
}

// From outside. Natural life is put where such life usually is; what the planet cannot hold dies again.
void CelestialBody::setLifeLevel(lType level)
{
	life.setGravity(getMass(), radius);
	life.setLifeLevel(level);
	const double amount = level == NONE ? 0.0 : level == SINGLECELL ? 0.5 : level == MULTICELL_SIMPLE ? 1.5 : 2.5;
	if (level <= INTELLIGENT_GLOBAL)
	{
		state.life = {};
		state.form = PlanetRules::formOf(getPlanet());
		if (planetType == GASGIANT)
			state.life[SKY] = amount;
		else
		{
			state.life[LAND] = amount;
			state.life[OCEAN] = PlanetRules::seaOf(state.form) >= 0 ? amount : 0.0;
			state.life[GROUND] = std::min(amount, 0.5);
			state.light = getStarlight();
		}
	}
	updateDerived();
}

void CelestialBody::colonize(int i, const sf::Color& c, std::string_view d, std::string_view cn)
{
	life = Life(i);
	life.giveCol(c);
	life.giveDesc(std::string(d));
	life.giveCivName(std::string(cn));
}

int CelestialBody::modernRandomWithLimits(int min, int max) const
{
	std::uniform_int_distribution<int> uniform(min, max);
	return uniform(simrng::engine());
}

std::string convertDoubleToString(double number)
{
	return std::to_string(static_cast<int>(number));
}

[[nodiscard]] std::string CelestialBody::generate_name()
{
	std::vector<std::string> name_first_part = {
		"Jup", "Jor", "Ear", "Mar", "Ven", "Cer", "Sat", "Pl", "Nep", "Ur", "Ker", "Mer", "Jov", "Qur", "Deb", "Car",
		"Xet", "Nayt", "Erist", "Hamar", "Bjork", "Deat", "Limus", "Lant", "Hypor", "Hyper", "Tell", "It", "As", "Ka",
		"Po", "Yt", "Pertat"
	};
	std::vector<std::string> name_second_part = {"it", "enden", "orden", "eptux", "atur", "oper", "uqtor", "axax"};
	std::vector<std::string> name_third_part = {"er", "us", "o", "i", "atara", "ankara", "oxos", "upol", "ol", "eq"};


	int selectorOne = modernRandomWithLimits(0, static_cast<int>(name_first_part.size()) - 1);
	int selectorTwo = modernRandomWithLimits(0, static_cast<int>(name_second_part.size()) - 1);
	int selectorThree = modernRandomWithLimits(0, static_cast<int>(name_third_part.size()) - 1);

	std::string number = "";

	if (modernRandomWithLimits(0, 100) < 20) number = " " + convertDoubleToString(modernRandomWithLimits(100, 999));


	std::string name = name_first_part[selectorOne] + name_second_part[selectorTwo] + name_third_part[selectorThree] + number;

	return name;
}

CelestialBody::GoldilockInfo CelestialBody::getGoldilockInfo() const noexcept
{
	const double radius = getRadius();
	const double temp = getTemp();
	if (!std::isfinite(radius) || !(radius > 0.0) ||
		!std::isfinite(temp) || !(temp > 0.0))
		return { 0.0, 0.0 };

	const auto goldilock_inner_rad = (tempConstTwo * radius * radius * temp) / inner_goldi_temp;
	const auto goldilock_outer_rad = (tempConstTwo * radius * radius * temp) / outer_goldi_temp;
	if (!std::isfinite(goldilock_inner_rad) || !std::isfinite(goldilock_outer_rad) ||
		!(goldilock_inner_rad > 0.0) || !(goldilock_outer_rad > goldilock_inner_rad))
		return { 0.0, 0.0 };
	return { goldilock_inner_rad, goldilock_outer_rad };
}