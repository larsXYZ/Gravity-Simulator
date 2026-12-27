#pragma once
#include "CONSTANTS.h"
#include <cmath>
#include <vector>
#include <string>
#include <SFML/Graphics/Color.hpp>
#include <random>

class Life {
private:
	int id;
	double biomass;
	lType type;
	int lifeLevel;
	bool expand;
	std::string description;
	std::string civName;
	int timer;
	sf::Color lifeColor;

public:
	// Constructors
	Life();
	explicit Life(int i);

	// Life functions
	void giveId(int i);
	void giveCol(sf::Color c);
	void giveDesc(std::string d);
	void giveCivName(std::string cn);
	void update(double supportedBM, int t, double rad);
	void kill();
	[[nodiscard]] bool willExp() const noexcept;
	void genDesc();
	void genCivName();

	// Setters
	void setLifeLevel(lType level);
	void setBiomass(double b) { biomass = b < 0 ? 0 : b; }

	// Getters
	[[nodiscard]] lType getTypeEnum() const;
	[[nodiscard]] double getBmass() const;
	[[nodiscard]] const std::string getTypeString() const;
	[[nodiscard]] int getId() const;
	[[nodiscard]] sf::Color getCol() const;
	[[nodiscard]] const std::string& getDesc() const;
	[[nodiscard]] const std::string& getCivName() const;

private:
	static int modernRandomWithLimits(int min, int max);
};
