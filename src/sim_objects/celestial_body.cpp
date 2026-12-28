#include "celestial_body.h"
#include "../HeatSim.h"
#include "../roche_limit.h"
#include "../rng.h"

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
	circle.setPosition(position);

	initializeFuel();
	updateRadiAndType(); // recalculate with correct fuel fraction

	// Set steady-state temperature: cooling = fusion → SBconst * r² * T = fusionEnergy()
	double fe = fusionEnergy();
	if (fe > 0.0 && radius > 0.0)
		setTemp(fe / (SBconst * radius * radius));

	//DETERMINING NUMBER OF ATMOSPHERE LINES, FOR GASGIANT PHASE
	numAtmoLines = modernRandomWithLimits(minAtmoLayer, maxAtmoLayer);
	for (int i = 0; i < numAtmoLines; i++) atmoLinesBrightness.push_back(
		modernRandomWithLimits(-brightnessVariance, brightnessVariance));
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
		return "A rare, extremely massive and luminous star nearing the end of its life.";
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
	updateVisualProperties();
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
	const static StarColorInterpolator interpolator;
	return interpolator.getStarColor(getTemp());	
}

double CelestialBody::maxFuel() const noexcept
{
	if (planetType == STAR)
		return getMass() * INITIAL_FUEL_PER_MASS;
	if (planetType == BROWNDWARF)
		return getMass() * INITIAL_FUEL_PER_MASS * BROWNDWARF_FUEL_FRACTION;
	return 0.0;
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
		updateVisualProperties();
		updateRadius();
	}

	// Brown dwarf fuel depleted — mass ladder reclassifies as gas giant
	if (planetType == BROWNDWARF && fuel <= 0.0)
		updateRadiAndType();

	if (heat_enabled)
		coolDown(timestep);
	setColor();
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

void CelestialBody::updateRadiAndType() noexcept
{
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
	updateVisualProperties();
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

void CelestialBody::updateVisualProperties() noexcept
{
	switch (planetType)
	{
	case ROCKY:
		density = 0.5;
		circle.setOutlineThickness(0);
		circle.setPointCount(30);
		break;
	case TERRESTRIAL:
		density = 0.5;
		circle.setPointCount(40);
		break;
	case GASGIANT:
		density = 0.3;
		circle.setPointCount(50);
		break;
	case BROWNDWARF:
		density = DENSITY_BROWNDWARF;
		circle.setOutlineColor(sf::Color(180, 80, 50, 60));
		circle.setOutlineThickness(2);
		circle.setPointCount(60);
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
		circle.setPointCount(static_cast<int>(interpolate(90, 150, getMass(), GASGIANTLIMIT, STARLIMIT)));
		circle.setOutlineThickness(static_cast<float>(interpolate(3, 10, getMass(), GASGIANTLIMIT, STARLIMIT)));
		break;
		}
	case WHITEDWARF:
		density = DENSITY_WHITEDWARF;
		circle.setOutlineColor(sf::Color(220, 220, 255, 40));
		circle.setOutlineThickness(1);
		circle.setPointCount(30);
		break;
	case NEUTRONSTAR:
		density = DENSITY_NEUTRONSTAR;
		circle.setOutlineColor(sf::Color(200, 200, 220, 40));
		circle.setOutlineThickness(1);
		circle.setPointCount(20);
		break;
	case BLACKHOLE:
		density = INFINITY;
		circle.setOutlineColor(sf::Color(255, 255, 255, 255));
		circle.setFillColor(sf::Color(20, 20, 20));
		circle.setOutlineThickness(2);
		circle.setPointCount(20);
		break;
	}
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
	circle.setRadius(radius);
	circle.setOrigin(radius, radius);
}

void CelestialBody::incMass(double m) noexcept
{
	const auto prevType = planetType;
	setMass(getMass() + m);
	updateRadiAndType();
	if (prevType != planetType)
		initializeFuel();
}

// Takes mass out of the body, with its share of heat and fuel. Unlike incMass it never
// refuels: a dying star that sheds down to a brown dwarf stays a dying star.
CelestialBody CelestialBody::splitOff(double m)
{
	CelestialBody part(*this);
	const double share = m / getMass();
	part.setMass(m);
	part.tEnergy *= share;
	part.fuel *= share;

	setMass(getMass() - m);
	tEnergy -= part.tEnergy;
	fuel -= part.fuel;
	updateRadiAndType();
	return part;
}

void CelestialBody::setTidalStretch(double stretch, sf::Vector2f towards) noexcept
{
	tidal_stretch = stretch;
	if (stretch > 0.0)
		tidal_angle = static_cast<float>(std::atan2(towards.y, towards.x) * 180.0 / PI);
}

// Egg shape of the same area, pointing at the heavy body.
void CelestialBody::applyTidalStretch(sf::CircleShape& shape) const
{
	const auto length = static_cast<float>(1.0 + tidal_stretch);
	shape.setScale(length, 1.0f / std::sqrt(length));
	shape.setRotation(tidal_angle);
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

sf::Color CelestialBody::getShineColor() const noexcept
{
	switch (planetType) {
	case WHITEDWARF:
		return sf::Color(220, 220, 255);
	case NEUTRONSTAR:
		if (subType == PULSAR)   return sf::Color(140, 230, 255);
		if (subType == MAGNETAR) return sf::Color(200, 160, 255);
		return sf::Color(200, 200, 220);
	default:
		return getStarCol();
	}
}

void CelestialBody::draw_thermal_shine(sf::RenderTarget& window) const
{
	double temp = getTemp();
	if (!std::isfinite(temp) || temp < 700.0) return;

	sf::Color col = getShineColor();

	// Surface glow — always covers the body when hot enough
	double surface_intensity = std::clamp((temp - 700.0) / 800.0, 0.0, 1.0);
	col.a = static_cast<sf::Uint8>(255 * surface_intensity);
	render_shine(window, position, col, getRadius() * 1.2);

	// Short-range shine — visible halo beyond the surface
	if (temp > 2000.0) {
		double short_range_intensity = std::clamp((temp - 2000.0) / 5000.0, 0.0, 1.0);
		col.a = static_cast<sf::Uint8>(200 * short_range_intensity);
		double short_range_mult = 2.0 + short_range_intensity * 2.0;
		render_shine(window, position, col, getRadius() * short_range_mult);
	}

	// Long-range luminosity — the big glow visible from far away
	if (temp > 4000.0) {
		double luminosity_factor = std::cbrt(temp / 1000.0) * std::sqrt(radius);
		col.a = 50;
		render_shine(window, position, col, luminosity_factor * 10.0);
	}
}

void CelestialBody::draw_gas_planet_atmosphere(sf::RenderTarget& window) const
{
	for (size_t i = 0; i < atmoLinesBrightness.size(); i++)
	{
		sf::CircleShape atmoLine;

		//SETTING FEATURES
		int temp_lines = (numAtmoLines - 1);
		atmoLine.setRadius(
			circle.getRadius() - i * i * i * circle.getRadius() / (temp_lines * temp_lines * temp_lines));
		atmoLine.setOrigin(atmoLine.getRadius(), atmoLine.getRadius());
		atmoLine.setPosition(circle.getPosition());
		atmoLine.setOutlineThickness(0);
		applyTidalStretch(atmoLine);

		//FINDING COLOR
		auto temp_effect = temperature_effect(getTemp());
		double r = atmoColor.r + atmoLinesBrightness[i] + temp_effect.r;
		double g = atmoColor.g + atmoLinesBrightness[i] + temp_effect.g;
		double b = atmoColor.b + atmoLinesBrightness[i] + temp_effect.b;

		r = std::clamp(r, 0., 255.);
		g = std::clamp(g, 0., 255.);
		b = std::clamp(b, 0., 255.);

		atmoLine.setFillColor(sf::Color(r, g, b));
		window.draw(atmoLine);
	}
}

void CelestialBody::draw_pulsar_beams(sf::RenderTarget& window) const
{
	double angle = std::fmod(age * PULSAR_ROTATION_SPEED, 2.0 * PI);
	double beamLen = radius * PULSAR_BEAM_LENGTH_MULT;

	for (int beam = 0; beam < 2; beam++)
	{
		double beamAngle = angle + beam * PI;

		sf::VertexArray tri(sf::Triangles, 3);

		// Center vertex (bright)
		tri[0].position = position;
		tri[0].color = sf::Color(100, 240, 255, 100);

		// Two outer vertices (transparent)
		double leftAngle = beamAngle - PULSAR_BEAM_WIDTH;
		double rightAngle = beamAngle + PULSAR_BEAM_WIDTH;

		tri[1].position = sf::Vector2f(
			position.x + std::cos(leftAngle) * beamLen,
			position.y + std::sin(leftAngle) * beamLen);
		tri[1].color = sf::Color(100, 240, 255, 0);

		tri[2].position = sf::Vector2f(
			position.x + std::cos(rightAngle) * beamLen,
			position.y + std::sin(rightAngle) * beamLen);
		tri[2].color = sf::Color(100, 240, 255, 0);

		window.draw(tri);
	}
}

void CelestialBody::draw_magnetar_glow(sf::RenderTarget& window) const
{
	double pulse = 0.7 + 0.3 * std::sin(age * MAGNETAR_PULSE_SPEED);
	auto pulseAlpha = [pulse](int base) -> sf::Uint8 {
		return static_cast<sf::Uint8>(std::min(255.0, base * pulse));
	};

	// Wide purple halo — pulsating
	sf::Color outerCol(120, 60, 255, pulseAlpha(45));
	render_shine(window, position, outerCol, radius * 22.0 * MAGNETAR_GLOW_SIZE_MULT);

	// Mid-range magenta glow
	sf::Color midCol(160, 80, 255, pulseAlpha(100));
	render_shine(window, position, midCol, radius * 10.0 * MAGNETAR_GLOW_SIZE_MULT);

	// Intense inner glow
	sf::Color innerCol(200, 140, 255, pulseAlpha(180));
	render_shine(window, position, innerCol, radius * 4.5);

	// Searing bright core
	sf::Color coreCol(220, 180, 255, pulseAlpha(250));
	render_shine(window, position, coreCol, radius * 2.0);
}

void CelestialBody::drawLifeSurface(sf::RenderTarget& window) const
{
	const int lvl = static_cast<int>(life.getTypeEnum());
	if (lvl < 4) return;

	const double biomass = life.getBmass();
	const double density = supportedBiomass > 0
		? std::clamp(biomass / supportedBiomass, 0.0, 1.0)
		: (biomass > 0 ? 1.0 : 0.0);
	if (density <= 0.0) return;

	// Visual richness scales with absolute biomass (log), so a growing
	// civilization keeps gaining lights/industry/stations indefinitely.
	const double bioScale = std::log10(1.0 + biomass) / 4.5;
	const double richScale = std::min(1.4, 0.3 + 0.9 * bioScale);

	auto hash64 = [](uint64_t x) {
		x += 0x9e3779b97f4a7c15ULL;
		x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
		x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
		return x ^ (x >> 31);
	};
	auto frac = [](uint64_t h) { return (h >> 11) * (1.0 / 9007199254740992.0); };
	const uint64_t seedBase = static_cast<uint64_t>(id + 1000) * 0x100000001b3ULL;

	// Grey industrial surface patches (global civ and beyond), under the lights.
	if (lvl >= 5)
	{
		const int baseSpots = (lvl == 5) ? 16 : (lvl == 6) ? 30 : 22;
		const int spotCount = std::max(1, static_cast<int>(baseSpots * richScale * (0.5 + 0.5 * density)));
		sf::VertexArray spots(sf::Quads);
		spots.resize(spotCount * 4);
		const float spotHalf = static_cast<float>(std::max(radius * 0.055, 0.4));
		for (int i = 0; i < spotCount; ++i) {
			const uint64_t h1 = hash64(seedBase + 555000ULL + static_cast<uint64_t>(i) * 3);
			const uint64_t h2 = hash64(seedBase + 555001ULL + static_cast<uint64_t>(i) * 3);
			const uint64_t h3 = hash64(seedBase + 555002ULL + static_cast<uint64_t>(i) * 3);
			const double rFrac = std::sqrt(frac(h1)) * 0.85;
			const double ang = frac(h2) * 6.2831853;
			const sf::Vector2f p(
				position.x + static_cast<float>(std::cos(ang) * rFrac * radius),
				position.y + static_cast<float>(std::sin(ang) * rFrac * radius * 0.92));
			const auto alpha = static_cast<sf::Uint8>(95 + frac(h3) * 45);
			const sf::Color c(138, 140, 146, alpha);
			spots[i * 4 + 0] = sf::Vertex(sf::Vector2f(p.x - spotHalf, p.y - spotHalf), c);
			spots[i * 4 + 1] = sf::Vertex(sf::Vector2f(p.x + spotHalf, p.y - spotHalf), c);
			spots[i * 4 + 2] = sf::Vertex(sf::Vector2f(p.x + spotHalf, p.y + spotHalf), c);
			spots[i * 4 + 3] = sf::Vertex(sf::Vector2f(p.x - spotHalf, p.y + spotHalf), c);
		}
		window.draw(spots);
	}

	// City lights (global civ and beyond) / settlement dots (tribal).
	const int baseCount = (lvl == 4) ? 12 : (lvl == 5) ? 44 : (lvl == 6) ? 84 : 60;
	const int count = std::max(1, static_cast<int>(baseCount * richScale * (lvl == 4 ? (0.35 + 0.65 * density) : (0.5 + 0.5 * density))));
	sf::VertexArray quads(sf::Quads);
	quads.resize(count * 4);
	const float cityHalf = static_cast<float>(std::max(radius * 0.018, 0.12));
	for (int i = 0; i < count; ++i) {
		const uint64_t h1 = hash64(seedBase + static_cast<uint64_t>(i) * 3);
		const uint64_t h2 = hash64(seedBase + static_cast<uint64_t>(i) * 3 + 1);
		const uint64_t h3 = hash64(seedBase + static_cast<uint64_t>(i) * 3 + 2);
		const double rFrac = std::sqrt(frac(h1)) * 0.82;
		const double ang = frac(h2) * 6.2831853;
		const sf::Vector2f p(
			position.x + static_cast<float>(std::cos(ang) * rFrac * radius),
			position.y + static_cast<float>(std::sin(ang) * rFrac * radius * 0.92));
		sf::Color c;
		if (lvl == 4) {
			c = sf::Color(240, 220, 180, 150);
		} else {
			const auto alpha = static_cast<sf::Uint8>(200 + frac(h3) * 55);
			c = sf::Color(255, 222, 168, alpha);
		}
		quads[i * 4 + 0] = sf::Vertex(sf::Vector2f(p.x - cityHalf, p.y - cityHalf), c);
		quads[i * 4 + 1] = sf::Vertex(sf::Vector2f(p.x + cityHalf, p.y - cityHalf), c);
		quads[i * 4 + 2] = sf::Vertex(sf::Vector2f(p.x + cityHalf, p.y + cityHalf), c);
		quads[i * 4 + 3] = sf::Vertex(sf::Vector2f(p.x - cityHalf, p.y + cityHalf), c);
	}
	window.draw(quads);

	// Orbiting space stations for interplanetary civs and colonies.
	if (lvl >= 6)
	{
		int stations = (lvl == 6) ? 1 : 2;
		if (biomass > 3000) ++stations;
		if (biomass > 30000) ++stations;
		if (biomass > 300000) ++stations;
		stations = std::min(stations, 5);
		for (int s = 0; s < stations; ++s) {
			const uint64_t h1 = hash64(seedBase + 7919ULL + static_cast<uint64_t>(s) * 3);
			const uint64_t h2 = hash64(seedBase + 7920ULL + static_cast<uint64_t>(s) * 3);
			const uint64_t h3 = hash64(seedBase + 7921ULL + static_cast<uint64_t>(s) * 3);
			const double orbitR = radius * (1.7 + 0.35 * s + frac(h1) * 0.3);
			const double speed = (0.0015 + frac(h2) * 0.002) * (s % 2 ? -1.0 : 1.0);
			const double ang = frac(h3) * 6.2831853 + age * speed;
			const sf::Vector2f sp(
				position.x + static_cast<float>(std::cos(ang) * orbitR),
				position.y + static_cast<float>(std::sin(ang) * orbitR * 0.82));
			const float sz = std::max(static_cast<float>(radius * 0.07 * (0.8 + 0.3 * bioScale)), 0.8f);
			// Solar panel truss (perpendicular to orbital motion), then grey hull.
			sf::RectangleShape panel(sf::Vector2f(sz * 7.0f, sz * 1.3f));
			panel.setOrigin(panel.getSize().x / 2.0f, panel.getSize().y / 2.0f);
			panel.setPosition(sp);
			panel.setRotation(static_cast<float>(ang * 57.29578) + (speed > 0 ? 90.0f : -90.0f));
			panel.setFillColor(sf::Color(95, 115, 155, 220));
			window.draw(panel);
			sf::CircleShape station(sz);
			station.setOrigin(sz, sz);
			station.setPosition(sp);
			station.setFillColor(sf::Color(178, 183, 192, 235));
			window.draw(station);
		}
	}
}

void CelestialBody::render(sf::RenderTarget& window) const
{
	circle.setPosition(position);
	applyTidalStretch(circle);

	switch (getType())
	{
	case ROCKY:
	case TERRESTRIAL:
		draw_thermal_shine(window);
		window.draw(circle);
		drawLifeSurface(window);
		break;

	case GASGIANT:
		draw_thermal_shine(window);
		draw_gas_planet_atmosphere(window);
		break;

	case BROWNDWARF:
	case STAR:
		window.draw(circle);
		draw_thermal_shine(window);
		break;

	case WHITEDWARF:
		draw_thermal_shine(window);
		window.draw(circle);
		break;

	case NEUTRONSTAR:
		draw_thermal_shine(window);
		if (subType == PULSAR) draw_pulsar_beams(window);
		if (subType == MAGNETAR) draw_magnetar_glow(window);
		window.draw(circle);
		break;

	case BLACKHOLE:
		// Outline glow drawn here (gets bloomed); dark disc drawn separately after bloom
		{
			auto savedFill = circle.getFillColor();
			circle.setFillColor(sf::Color::Transparent);
			window.draw(circle);
			circle.setFillColor(savedFill);
		}
		break;
	}
}

void CelestialBody::render_blackhole_disc(sf::RenderTarget& window) const
{
	if (planetType != BLACKHOLE) return;
	circle.setPosition(position);
	auto savedOutline = circle.getOutlineColor();
	circle.setOutlineColor(sf::Color::Transparent);
	window.draw(circle);
	circle.setOutlineColor(savedOutline);
}

void CelestialBody::setColor() noexcept
{
	switch (getType())
	{
	case ROCKY:
	case TERRESTRIAL:
		{
		auto temp_effect = temperature_effect(getTemp());
		const double br = randBrightness;
		auto clamp255 = [](double v) { return static_cast<sf::Uint8>(std::clamp(static_cast<int>(v), 0, 255)); };
		sf::Color col = (getType() == ROCKY)
			? sf::Color(clamp255(112 + br + temp_effect.r), clamp255(92 + br + temp_effect.g), clamp255(80 + br + temp_effect.b))
			: sf::Color(clamp255(84 + br + temp_effect.r), clamp255(104 + br + temp_effect.g), clamp255(128 + br + temp_effect.b));
		// Life tint: green biosphere, then civilization color for advanced stages.
		const int lvl = static_cast<int>(life.getTypeEnum());
		if (lvl >= 1)
		{
			const double density = supportedBiomass > 0
				? std::clamp(life.getBmass() / supportedBiomass, 0.0, 1.0)
				: (life.getBmass() > 0 ? 1.0 : 0.0);
			auto blend = [&](sf::Color to, double f) {
				col = sf::Color(
					static_cast<sf::Uint8>(col.r + (to.r - col.r) * f),
					static_cast<sf::Uint8>(col.g + (to.g - col.g) * f),
					static_cast<sf::Uint8>(col.b + (to.b - col.b) * f));
			};
			if (lvl <= 3)
			{
				const double stageF = (lvl == 1) ? 0.4 : (lvl == 2) ? 0.7 : 1.0;
				blend(sf::Color(70, 170, 85), 0.55 * density * stageF);
			}
			else
			{
				blend(sf::Color(70, 170, 85), 0.35 * density);
				const sf::Color civ = life.getCol();
				const sf::Color lightCiv(
					static_cast<sf::Uint8>((civ.r + 255) / 2),
					static_cast<sf::Uint8>((civ.g + 255) / 2),
					static_cast<sf::Uint8>((civ.b + 255) / 2));
				blend(lightCiv, 0.28 * density);
			}
		}
		circle.setFillColor(col);
		break;
		}
	case GASGIANT:
		circle.setOutlineThickness(0);
		circle.setFillColor(sf::Color::Transparent);
		break;
	case BROWNDWARF:
		circle.setFillColor(sf::Color(180, 80, 50));
		circle.setOutlineColor(sf::Color(180, 80, 50, 30));
		break;
	case STAR:
		circle.setFillColor(getStarCol());
		circle.setOutlineColor(sf::Color(circle.getFillColor().r, circle.getFillColor().g, circle.getFillColor().b,
			20));
		break;
	case WHITEDWARF:
		circle.setFillColor(sf::Color(220, 220, 255));
		circle.setOutlineColor(sf::Color(220, 220, 255, 40));
		break;
	case NEUTRONSTAR:
		if (subType == PULSAR) {
			circle.setFillColor(sf::Color(140, 230, 255));
			circle.setOutlineColor(sf::Color(100, 210, 255, 50));
		} else if (subType == MAGNETAR) {
			circle.setFillColor(sf::Color(200, 160, 255));
			circle.setOutlineColor(sf::Color(180, 120, 255, 50));
		} else {
			circle.setFillColor(sf::Color(160, 200, 255));
			circle.setOutlineColor(sf::Color(140, 180, 255, 50));
		}
		break;
	case BLACKHOLE:
		break;
	}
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

	circle.setOutlineColor(sf::Color(atmoColor.r, atmoColor.g, atmoColor.b, atmoCur * atmoAlphaMult));
	circle.setOutlineThickness(sqrt(atmoCur) * atmoThicknessMult);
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