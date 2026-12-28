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
	case ROCKY:
		if (getMass() < ROCKYLIMIT * 0.4) return "Asteroid";
		return "Dwarf planet";
	case TERRESTRIAL:
		if (getMass() > (ROCKYLIMIT + TERRESTRIALLIMIT) / 2.0) return "Super-Earth";
		return "Earth-like";
	case GASGIANT:
		if (getMass() > TERRESTRIALLIMIT + (BROWNDWARFLIMIT - TERRESTRIALLIMIT) * 0.66) return "Super-Jupiter";
		if (getMass() > TERRESTRIALLIMIT + (BROWNDWARFLIMIT - TERRESTRIALLIMIT) * 0.33) return "Jupiter-like";
		return "Neptune-like";
	case BROWNDWARF:
		return "Brown dwarf";
	case STAR:
		if (fuelFraction() < GIANT_PHASE_BEGIN)
		{
			if (getMass() > (GASGIANTLIMIT + STARLIMIT) / 2.0) return "Red supergiant";
			return "Red giant";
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
	default:
		return "Unknown";
	}
}

std::string CelestialBody::getObjectDescription() const
{
	// Keep in sync with getDisplayName() so every classified variant has a short
	// educational blurb. Plain ASCII only to stay encoding-safe.
	const std::string displayName = getDisplayName();

	if (displayName == "Asteroid")
		return "A small airless rocky body left over from system formation.";
	if (displayName == "Dwarf planet")
		return "A round rocky body too small to clear its orbital neighborhood.";
	if (displayName == "Earth-like")
		return "A rocky world with oceans and an atmosphere, a prime candidate for life.";
	if (displayName == "Super-Earth")
		return "A rocky world heavier than Earth, often with a thicker atmosphere.";
	if (displayName == "Neptune-like")
		return "A cold ice giant with a deep atmosphere and no solid surface.";
	if (displayName == "Jupiter-like")
		return "A gas giant of hydrogen and helium with a thick atmosphere.";
	if (displayName == "Super-Jupiter")
		return "A massive gas giant near the threshold where fusion could begin.";
	if (displayName == "Brown dwarf")
		return "A failed star, too light for hydrogen fusion, glowing from leftover heat.";
	if (displayName == "Red dwarf")
		return "A cool, low-mass star; the most common and longest-lived kind.";
	if (displayName == "Orange dwarf")
		return "A stable, medium-cool star with a long and steady life.";
	if (displayName == "Yellow dwarf")
		return "A Sun-like star steadily fusing hydrogen in its core.";
	if (displayName == "White star")
		return "A hot, bright main-sequence star more massive than the Sun.";
	if (displayName == "Blue giant")
		return "A massive hot star that burns fuel fast and dies young.";
	if (displayName == "Blue supergiant")
		return "A rare, extremely massive star, so bright that it uses up its fuel in a few million years.";
	if (displayName == "Red giant")
		return "A swollen, cooling star that expands as its core fuel runs low.";
	if (displayName == "Red supergiant")
		return "An enormous dying star destined to explode as a supernova.";
	if (displayName == "White dwarf")
		return "The dense cooling core left behind by a dying star.";
	if (displayName == "Pulsar")
		return "A rapidly spinning compact star sweeping lighthouse-like beams across space.";
	if (displayName == "Magnetar")
		return "A compact star with an extraordinarily powerful magnetic field.";
	if (displayName == "Neutron star")
		return "The ultra-dense collapsed core of a massive star.";
	if (displayName == "Supermassive black hole")
		return "A giant gravitational sink anchoring the center of a galaxy, where not even light escapes.";
	if (displayName == "Black hole")
		return "A region so dense that not even light can escape its gravity.";
	return "Its nature has not been classified yet.";
}

const std::string& CelestialBody::getName() const noexcept
{
	return name;
}

void CelestialBody::giveID(int i) noexcept
{
	id = i;
	life.giveId(i);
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

std::string CelestialBody::getFlavorTextLife() const
{
	std::string baseText = "";
	if (life.getTypeEnum() >= 4 && !life.getCivName().empty())
	{
		baseText = "The " + life.getCivName() + ".\n";
		if (!life.getDesc().empty())
			baseText += life.getDesc() + ". ";
	}

	switch (static_cast<int>(life.getTypeEnum()))
	{
	case 0:
		return "Lifeless planet. Either the conditions for life are not met or life has yet to evolve.";
	case 1:
		return "Organisms that consist of one cell. The first form of life. Often lives in fluids in, on, or under the surface.";
	case 2:
		return "Aggregate from either cell division or individuals cells coming together. The next step in the evolution of life.";
	case 3:
		return "Enormous numbers of cells work together to support a sizable lifeform. These can often be found roaming the surface of the planet.";
	case 4:
		return baseText + "The organisms have developed intelligence and are banding together in groups. Often using simple technology.";
	case 5:
		return baseText + "The organisms are now the dominant species on the planet. They have created advanced technology and culture.";
	case 6:
		return baseText + "The organisms technology has enabled them to spread to other planets. Only a truly devestating event can end their civilization now.";
	case 7:
		return baseText + "An outpost made by the organisms. With time it will grow into a fully capable part of the civilization.";
	default:
		return "Do not look into the void.";
	}
}

sf::Color CelestialBody::getStarCol() const noexcept
{
	return heat_color(getTemp());
}

double CelestialBody::maxFuel() const noexcept
{
	if (planetType == STAR)
		return getMass() * INITIAL_FUEL_PER_MASS;
	if (planetType == BROWNDWARF)
		return getMass() * INITIAL_FUEL_PER_MASS * BROWNDWARF_FUEL_FRACTION;
	return 0.0;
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
	double m = getMass();
	double expectedFuel = 0.0;
	if (m >= GASGIANTLIMIT)
		expectedFuel = m * INITIAL_FUEL_PER_MASS;
	else if (m >= BROWNDWARFLIMIT)
		expectedFuel = m * INITIAL_FUEL_PER_MASS * BROWNDWARF_FUEL_FRACTION;

	// Only set fuel if it would increase (don't reset a star that's already burning)
	if (expectedFuel > fuel)
		fuel = expectedFuel;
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

void CelestialBody::coolDown(int t) noexcept
{
	// Thermal radiation loss (Stefan-Boltzmann law)
	double cooling = calculate_cooling(getTemp(), radius, t);

	// Compact remnants (white dwarfs and neutron stars, including pulsar and
	// magnetar subtypes which share the NEUTRONSTAR type) have a much larger
	// heat reservoir than the toy single-temperature capacity. Slow their
	// radiative cooling by REMNANT_COOLING_SLOWDOWN so T(t) = T0 * exp(-t/tau)
	// has an hours-long time constant (WD600 ~18.1 h, NS600 ~22.3 h at 1x)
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

void CelestialBody::absorbHeat(double e, int t) noexcept
{
	tEnergy += (e * (1 + greenHouseEffectMult * atmoCur));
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

void CelestialBody::update_planet_sim(double timestep, bool heat_enabled, double fuelBurnRate)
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
	updateAtmosphere(timestep);
	updateLife(timestep);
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
	if (std::find(ignore_ids.begin(), ignore_ids.end(), ignored_id) == ignore_ids.end()) {
		ignore_ids.push_back(ignored_id);
	}
}

bool CelestialBody::isIgnoring(int check_id) const noexcept
{
	return std::find(ignore_ids.begin(), ignore_ids.end(), check_id) != ignore_ids.end();
}

void CelestialBody::becomeAbsorbedBy(CelestialBody& absorbing_planet)
{
	markForRemoval();
	absorbing_planet.collision(*this);
	absorbing_planet.incMass(getMass());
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
		updateMainSequenceType();
	}

	// A shedding body does not shrink at once when it becomes a denser type.
	if (prevType != planetType && (shedding || swelling != 1.0))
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

void CelestialBody::updateMainSequenceType() noexcept
{
	if (getMass() < ROCKYLIMIT)
		planetType = ROCKY;
	else if (getMass() < TERRESTRIALLIMIT)
		planetType = TERRESTRIAL;
	else if (getMass() < BROWNDWARFLIMIT)
		planetType = GASGIANT;
	else if (getMass() < GASGIANTLIMIT)
		planetType = (fuel > 0.0) ? BROWNDWARF : GASGIANT;
	else
		planetType = STAR;
}

void CelestialBody::updateDensity() noexcept
{
	switch (planetType)
	{
	case ROCKY:
		density = 0.5;
		break;
	case TERRESTRIAL:
		density = 0.5;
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

// Shrinks to the normal size after shedding.
void CelestialBody::settle(double timestep) noexcept
{
	if (swelling == 1.0)
		return;
	swelling = RocheLimit::eased(swelling, 1.0, timestep, RocheLimit::SETTLING_TIME);
	if (swelling < 1.0001)
		swelling = 1.0;
	updateDensity();
	updateRadius();
}

void CelestialBody::collision(const CelestialBody& p)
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
}

void CelestialBody::updateAtmosphere(int t) noexcept
{
	if (planetType != TERRESTRIAL)
	{
		if (planetType == ROCKY)
		{
			atmoCur = 0;
			return;
		}
		return;
	}

	if (getTemp() < 600 && getTemp() > 200 && atmoCur < atmoPot)
	{
		atmoCur += t * 0.05;
		if (atmoCur > atmoPot) atmoCur = atmoPot;
	}
	else
	{
		atmoCur -= t * 0.1;

		if (atmoCur < 0) atmoCur = 0;
	}
}

void CelestialBody::updateLife(int t)
{
	const int level = static_cast<int>(life.getTypeEnum());
	if (planetType == TERRESTRIAL)
	{
		supportedBiomass = 100000 / (1 + (LIFE_PREFERRED_TEMP_MULTIPLIER *
			pow((getTemp() - LIFE_PREFERRED_TEMP), 2) + LIFE_PREFERRED_ATMO_MULTIPLIER * pow(
				(atmoCur - LIFE_PREFERRED_ATMO), 2))) - 5000;
		if (supportedBiomass < 0) supportedBiomass = 0;

		// Technological civilizations and their colonies can sustain themselves
		// even on worlds that cannot naturally support life.
		const double lifeSupport =
			(level >= INTELLIGENT_INTERPLANETARY && supportedBiomass < TECH_COLONY_SUPPORT_FLOOR)
				? TECH_COLONY_SUPPORT_FLOOR : supportedBiomass;
		life.update(lifeSupport, t, radius);
	}
	else if (planetType == ROCKY && level >= INTELLIGENT_INTERPLANETARY)
	{
		// Natural life cannot arise on rocky worlds, but tech colonies can persist there.
		supportedBiomass = 0;
		life.update(TECH_COLONY_SUPPORT_FLOOR, t, radius);
	}
	else
	{
		supportedBiomass = 0;
		life.kill();
	}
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