#pragma once
#include <SFML/Graphics.hpp>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <string>
#include "CONSTANTS.h"

struct DistanceCalculationResult
{
	double dx{ 0.0 };
	double dy{ 0.0 };
	double dist{ 0.0 };
	double rad_dist{ 0.0 };
};

struct Acceleration2D
{
	float x{ 0.0 };
	float y{ 0.0 };
};

namespace PhysicsUtils {

// The mass of a body as the game shows it: one decimal under 10, whole numbers from there on.
inline std::string massText(double mass)
{
    if (mass < 0.05) return "<0.1"; // would read as zero
    if (mass >= 9.95) return std::to_string(std::max(10, static_cast<int>(mass)));
    char text[16];
    std::snprintf(text, sizeof text, "%.1f", mass);
    return text;
}

// The distance between the centres at which two bodies collide: a little inside each other, so that the
// smaller one is seen going into the ground. At most to its middle, else tiny bodies would hardly ever meet.
inline double contactDistance(double radius_a, double radius_b)
{
    return radius_a + radius_b - std::min(COLLISION_DEPTH, std::min(radius_a, radius_b));
}

// Whether two bodies collide now. dx, dy, velocity: of one compared with the other. All whose circles overlap do:
// when they are deep enough inside each other, or when they do not come closer any more after the next dt.
// So those that graze do not pass, or circle inside the ground, and fast ones are not on the other side by then.
inline bool collide(double dx, double dy, sf::Vector2f velocity, double radius_a, double radius_b, double dt)
{
    const double dist2 = dx * dx + dy * dy;
    const double touching = radius_a + radius_b;
    if (dist2 >= touching * touching) return false;
    const double contact = contactDistance(radius_a, radius_b);
    if (dist2 < contact * contact) return true;

    const double speed2 = static_cast<double>(velocity.x) * velocity.x + static_cast<double>(velocity.y) * velocity.y;
    return -(dx * velocity.x + dy * velocity.y) <= speed2 * dt; // the time until they are closest, times speed2
}

template <typename T1, typename T2>
DistanceCalculationResult calculateDistance(const T1& p1, const T2& p2)
{
    DistanceCalculationResult result;
    result.dx = p2.getPosition().x - p1.getPosition().x;
    result.dy = p2.getPosition().y - p1.getPosition().y;
    result.dist = std::hypot(result.dx, result.dy);
    result.rad_dist = p1.getRadius() + p2.getRadius();
    return result;
}

// Specialization for types that don't have getPosition/getRadius but have position/radius members
struct PhysicsBody
{
	sf::Vector2f position;
	sf::Vector2f velocity;
	double mass;
	double radius;
	BodyType type;

    sf::Vector2f getPosition() const { return position; }
    double getRadius() const { return radius; }
    double getMass() const { return mass; }
	BodyType getType() const { return type; }
};

template <typename T>
double accumulate_acceleration(const DistanceCalculationResult& distance_info,
    Acceleration2D& acceleration,
    const T& other_planet)
{
    const auto A = G * other_planet.getMass() / std::max(distance_info.dist * distance_info.dist, 0.01);
    const auto angle = atan2(distance_info.dy, distance_info.dx);

    acceleration.x += static_cast<float>(cos(angle) * A);
    acceleration.y += static_cast<float>(sin(angle) * A);

    return A;
}

// Specialization for PhysicsBody which uses .mass
inline double accumulate_acceleration_body(const DistanceCalculationResult& distance_info,
    Acceleration2D& acceleration,
    double other_mass)
{
    const auto A = G * other_mass / std::max(distance_info.dist * distance_info.dist, 0.01);
    const auto angle = atan2(distance_info.dy, distance_info.dx);

    acceleration.x += static_cast<float>(cos(angle) * A);
    acceleration.y += static_cast<float>(sin(angle) * A);

    return A;
}

// Helper for segment-circle intersection
inline bool segmentIntersectsCircle(sf::Vector2f start, sf::Vector2f end, sf::Vector2f circlePos, float radius, sf::Vector2f& intersection)
{
    sf::Vector2f d = end - start;
    sf::Vector2f f = start - circlePos;
    
    float a = d.x*d.x + d.y*d.y;
    float b = 2*(f.x*d.x + f.y*d.y);
    float c = f.x*f.x + f.y*f.y - radius*radius;

    float discriminant = b*b - 4*a*c;
    if(discriminant < 0) return false;

    discriminant = sqrt(discriminant);
    float t1 = (-b - discriminant)/(2*a);
    float t2 = (-b + discriminant)/(2*a);

    if(t1 >= 0 && t1 <= 1)
    {
        intersection = start + t1*d;
        return true;
    }
    if(t2 >= 0 && t2 <= 1)
    {
        intersection = start + t2*d;
        return true;
    }
    return false;
}

}

// Whether something moving freely around a mass will come closer to it than reach.
// position and velocity are relative to the mass; gm = G * mass.
inline bool willHit(sf::Vector2f position, sf::Vector2f velocity, double gm, double reach)
{
	const double distance = std::hypot(position.x, position.y);
	if (distance <= reach)
		return true;
	const double turning = static_cast<double>(position.x) * velocity.y - static_cast<double>(position.y) * velocity.x;
	const double energy = 0.5 * (static_cast<double>(velocity.x) * velocity.x + static_cast<double>(velocity.y) * velocity.y) - gm / distance;
	const bool inwards = position.x * velocity.x + position.y * velocity.y < 0.0f;
	if (!inwards && energy >= 0.0)
		return false; // leaves for good
	const double eccentricity = std::sqrt(std::max(0.0, 1.0 + 2.0 * energy * turning * turning / (gm * gm)));
	return turning * turning / (gm * (1.0 + eccentricity)) < reach;
}
