#pragma once
#include "../CONSTANTS.h"
#include "SimObject.h"
#include <SFML/Graphics.hpp>
#include <array>
#include <cstdint>
#include <random>
#include <vector>
#include <string_view>
#include "../Life.h"

class Space;

class CelestialBody : public SimObject {
private:
	std::string name = generate_name();

	//PHYSICAL
	BodyType planetType = ROCKY;

		//ATMOSPHERE
	double atmoCur = 0;
	double atmoPot = modernRandomWithLimits(0, (int)maxAtmo);
	sf::Color atmoColor = sf::Color(modernRandomWithLimits(0, 170), modernRandomWithLimits(0, 170), modernRandomWithLimits(0, 170));

	//LIFE
	Life life;
	double supportedBiomass = 0;

	//OTHER
	int id;
	int strongestAttractorId = -1;
	double strongestAttractorStrength = 0;
	bool marked_for_removal = false;

	//STELLAR EVOLUTION
	double fuel = 0.0;                         // hydrogen fuel reserve
	double age = 0.0;                          // accumulated simulation time
	StellarSubType subType = SUBTYPE_NONE;     // pulsar/magnetar variant
	double subTypeTimer = 0.0;                 // countdown for subtype phase

	//FOR DISINTEGRATION AND IGNORING
	double disintegrate_grace_end_time = 0;
	int torn_from = -1; // id of the body that tides tore into this piece and others; not saved
	bool torn_from_star = false; // the same for a body with a stellar interior
	std::vector<int> ignore_ids;

	//TIDES
	double tidal_stretch = 0;   // extra length along tidal_angle (radians); the look of the body and where its dust starts
	double tidal_angle = 0;
	double swelling = 1;        // radius compared with a normal body of this type and mass, see RocheLimit::SETTLING_TIME
	int shedding_to = -1;       // body that receives the mass shed now, for one SHEDDING event per episode

	//APPEARANCE (drawn by BodyRenderer)
	int randBrightness;
	int numBands;                              // darker and lighter bands of a gas giant
	std::array<std::int8_t, maxAtmoLayer> bandBrightness{};

public:
	friend class Space;

	struct GoldilockInfo {
		double min_rad;
		double max_rad;
	};

	// Constructors
	explicit CelestialBody(double m = 6.0, double xx = 0.0, double yy = 0.0, double xvv = 0.0, double yvv = 0.0);

	// Getters
	[[nodiscard]] BodyType getType() const noexcept { return planetType; }
	[[nodiscard]] static std::string getTypeString(BodyType type) noexcept;
	[[nodiscard]] std::string getDisplayName() const noexcept;
	[[nodiscard]] std::string getObjectDescription() const;
	[[nodiscard]] int getId() const noexcept override { return id; }
	[[nodiscard]] int getStrongestAttractorId() const noexcept { return strongestAttractorId; }
	[[nodiscard]] int getStrongestAttractorIdRef() const noexcept { return strongestAttractorId; }
	[[nodiscard]] const std::string& getName() const noexcept;
	[[nodiscard]] bool emitsHeat() const noexcept;
	[[nodiscard]] std::string getFlavorTextLife() const;
	[[nodiscard]] sf::Color getStarCol() const noexcept;
	[[nodiscard]] bool isMarkedForRemoval() const noexcept { return marked_for_removal; }
	[[nodiscard]] double getStrongestAttractorStrength() const noexcept { return strongestAttractorStrength; }
	[[nodiscard]] double fusionEnergy() const noexcept;
	[[nodiscard]] double thermalEnergy() const noexcept;
	[[nodiscard]] double giveThermalEnergy(int t) const noexcept;
	[[nodiscard]] double getCurrentAtmosphere() const noexcept { return atmoCur; }
	[[nodiscard]] double getAtmospherePotensial() const noexcept { return atmoPot; }
	[[nodiscard]] const Life& getLife() const noexcept { return life; }
	[[nodiscard]] double getSupportedBiomass() const noexcept { return supportedBiomass; }
	[[nodiscard]] GoldilockInfo getGoldilockInfo() const noexcept;
	[[nodiscard]] double getFuel() const noexcept { return fuel; }
	[[nodiscard]] double maxFuel() const noexcept;
	[[nodiscard]] double fuelFraction() const noexcept;
	[[nodiscard]] double getAge() const noexcept { return age; }
	[[nodiscard]] StellarSubType getSubType() const noexcept { return subType; }
	[[nodiscard]] sf::Color getAtmosphereColor() const noexcept { return atmoColor; }
	[[nodiscard]] int getBrightness() const noexcept { return randBrightness; }
	[[nodiscard]] int getBandCount() const noexcept { return numBands; }
	[[nodiscard]] int getBandBrightness(int band) const noexcept { return bandBrightness[band]; }

	// Setters
	void setName(const std::string& n) noexcept { name = n; }
	void setStrongestAttractorIdRef(int id) noexcept { strongestAttractorId = id; }
	void markForRemoval() noexcept { marked_for_removal = true; }
	void setStrongestAttractorStrength(double strength) noexcept { strongestAttractorStrength = strength; }
	void setMass(double m) noexcept override { SimObject::setMass(m); }
	void setAtmosphere(double a) noexcept { atmoCur = a; }
	void setAtmospherePotensial(double a) noexcept { atmoPot = a; }
	void setLifeLevel(lType level) noexcept { life.setLifeLevel(level); }
	void setFuel(double f) noexcept { fuel = f; }
	void setSubType(StellarSubType st) noexcept { subType = st; }
	void setType(BodyType t) noexcept;

	// Type classification helpers
	[[nodiscard]] bool isMainSequenceStar() const noexcept { return planetType == STAR; }
	[[nodiscard]] bool isAnyStarType() const noexcept;
	[[nodiscard]] bool isCompactRemnant() const noexcept;
	[[nodiscard]] bool isMagnetar() const noexcept { return planetType == NEUTRONSTAR && subType == MAGNETAR; }
	[[nodiscard]] bool canTidallyDisrupt() const noexcept { return isCompactRemnant(); }
	[[nodiscard]] bool isFuelDepleted() const noexcept { return planetType == STAR && fuel <= 0.0; }
	[[nodiscard]] bool hasFuel() const noexcept { return (planetType == STAR || planetType == BROWNDWARF) && fuel > 0.0; }

	// State checks
	[[nodiscard]] bool canDisintegrate(double curr_time) const noexcept;
	[[nodiscard]] bool disintegrationGraceTimeIsActive(double curr_time) const noexcept;
	[[nodiscard]] bool disintegrationGraceTimeOver(double curr_time) const noexcept;
	[[nodiscard]] bool isIgnoring(int id) const noexcept;

	// Tides
	[[nodiscard]] double getTidalStretch() const noexcept { return tidal_stretch; }
	[[nodiscard]] float getTidalAngle() const noexcept { return static_cast<float>(tidal_angle); }
	void followTide(double stretch, sf::Vector2f towards, double turn_rate, double timestep) noexcept;
	[[nodiscard]] double getSwelling() const noexcept { return swelling; }
	void settle(double timestep) noexcept;
	[[nodiscard]] int getSheddingTo() const noexcept { return shedding_to; }
	void setSheddingTo(int id) noexcept { shedding_to = id; }
	void loseMass(double m) noexcept;
	CelestialBody splitOff(double m);

	// State modifications
	[[nodiscard]] int getTornFrom() const noexcept { return torn_from; }
	void setTornFrom(int id, bool star) noexcept { torn_from = id; torn_from_star = star; }
	// A star or brown dwarf, also one that has shed so much that it is a gas giant by now: it keeps its fuel.
	[[nodiscard]] bool hasStellarInterior() const noexcept;
	[[nodiscard]] bool isTornFromStar() const noexcept { return torn_from_star; }
	// How much hotter than its temperature a piece of a star looks.
	[[nodiscard]] double getInnerHeat() const noexcept
	{
		return torn_from_star ? INNER_HEAT * (1.0 - std::exp(-age / INNER_HEAT_RISE)) * std::exp(-age / INNER_HEAT_TIME) : 0.0;
	}
	void setDisintegrationGraceTime(double grace_time, double curr_time) noexcept;
	void registerIgnoredId(int id);
	void clearIgnores() noexcept { ignore_ids.clear(); }
	void becomeAbsorbedBy(CelestialBody& absorbing_planet);
	void updateRadiAndType(bool shedding = false) noexcept;
	void initializeRemnantTemperature(bool force = false) noexcept;
	void resetAttractorMeasure() noexcept { strongestAttractorStrength = 0; }
	void incMass(double m) noexcept;
	void collision(const CelestialBody& p);
	void giveID(int i) noexcept;
	void coolDown(int t) noexcept;
	void absorbHeat(double e, int t) noexcept;
	void updateAtmosphere(int t) noexcept;
	void colonize(int i, const sf::Color& c, std::string_view d, std::string_view cn);

	// Simulation
	void update(double timestep) override;
	void update_planet_sim(double timestep, bool heat_enabled = true, double fuelBurnRate = 1.0);
	void updateLife(int t);
	[[nodiscard]] double getDist(const CelestialBody& forcer) const noexcept;

private:
	void updateMainSequenceType() noexcept;
	void updateDensity() noexcept;
	void updateRadius() noexcept;
	void initializeFuel() noexcept;

	[[nodiscard]] int modernRandomWithLimits(int min, int max) const;
	[[nodiscard]] std::string generate_name();
};

// Type alias for backward compatibility during transition
using Planet = CelestialBody;
