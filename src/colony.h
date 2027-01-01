#pragma once

#include <string>
#include <SFML/Graphics.hpp>

// A colony ship in flight. Space owns the fleet; the Space methods that launch,
// fly and draw it are in colony.cpp.
struct ColonyShip {
	sf::Vector2f pos;
	sf::Vector2f vel;
	int civId{-1};
	int sourceId{-1};
	int targetId{-1};
	std::string civName;
	std::string civDesc;
	sf::Color color;
	double launchedAt{0};
	int centralId{-1};
	double arrivalTime{0};
	double nextGuidanceTime{0};
	sf::Vector2f steerAccel{0.f, 0.f};
	bool guiding{false};
	bool needsPlan{false};
	bool directMode{false};
};
