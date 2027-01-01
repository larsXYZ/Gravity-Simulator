#include "orbit_path.h"

#include <algorithm>
#include <cmath>

#include "CONSTANTS.h"

sf::Vector2<double> OrbitPath::at(double t) const
{
	// Written from the nearest place outwards: exact there however long the path is.
	const double half = closed ? std::sin(t / 2) : std::sinh(t / 2);
	const double along = nearest - 2.0 * size * half * half;
	const double sideways = halfWidth * (closed ? std::sin(t) : std::sinh(t));
	return axis * along + sf::Vector2<double>(-axis.y, axis.x) * sideways;
}

OrbitPath orbitPath(sf::Vector2<double> position, sf::Vector2<double> velocity, double totalMass, double reach)
{
	OrbitPath path;
	const double strength = G * totalMass;
	const double distance = std::hypot(position.x, position.y);
	if (!(strength > 0.0) || !(distance > 0.0))
		return path;

	const double spin = position.x * velocity.y - position.y * velocity.x;
	const sf::Vector2<double> towardsNearest(velocity.y * spin / strength - position.x / distance,
		-velocity.x * spin / strength - position.y / distance);
	const double e = std::hypot(towardsNearest.x, towardsNearest.y);
	path.eccentricity = e;
	path.axis = e > 1e-9 ? towardsNearest / e : position / distance;

	const double energy = 0.5 * (velocity.x * velocity.x + velocity.y * velocity.y) - strength / distance;
	path.closed = energy < 0.0;
	// Exactly at escape speed the long axis is endless; very long looks the same.
	path.size = std::min(strength / (2.0 * std::abs(energy)), 1e9 * distance);
	path.nearest = spin * spin / strength / (1.0 + e);
	path.halfWidth = std::abs(spin) * std::sqrt(path.size / strength);
	path.end = path.closed ? PI
		: 2.0 * std::asinh(std::sqrt(std::max(reach - path.nearest, 0.0) / (2.0 * path.size * e)));
	return path;
}
