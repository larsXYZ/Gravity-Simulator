#pragma once

#include <SFML/System/Vector2.hpp>

// The path of one body around another, as if nothing else pulled on them.
// Maths only; drawn by OrbitLayer (visualization.cpp).
struct OrbitPath
{
	double eccentricity{ 0 };
	bool closed{ false };	// an ellipse; else it flies past or escapes
	double size{ 0 };		// half the long axis; 0: there is no path
	double nearest{ 0 };	// smallest distance between the two

	// Places relative to the other body, for t from -end to end. The nearest one is at 0,
	// and a closed path has its farthest at both ends.
	sf::Vector2<double> at(double t) const;
	double end{ 0 };

	sf::Vector2<double> axis{ 1, 0 };	// towards the nearest place, length 1
	double halfWidth{ 0 };
};

// From the relative position and velocity and the mass of both together. An open
// path is followed out to the distance `reach`.
OrbitPath orbitPath(sf::Vector2<double> position, sf::Vector2<double> velocity, double totalMass, double reach);
