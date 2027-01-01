#pragma once
#include <algorithm>
#include <cmath>

#include "CONSTANTS.h"
#include "sim_objects/celestial_body.h"

// How fast the direction from one body to the other turns, in radians per time unit.
inline double turnRate(const CelestialBody& from, const CelestialBody& to)
{
	const sf::Vector2f line = to.getPosition() - from.getPosition();
	const sf::Vector2f vel = to.getVelocity() - from.getVelocity();
	const double dist = std::max(std::hypot(line.x, line.y), 0.1f);
	return (line.x * vel.y - line.y * vel.x) / (dist * dist);
}

// The stretched victim and the flow out of its two tips. Used by its streams and by its
// debris when it bursts, which must fit together.
struct TidalShape
{
	sf::Vector2f inward; // towards the tip on the side of the heavy body
	sf::Vector2f side;
	double radius;
	double length, width; // half axes of the drawn ellipse, in radii
	double speed; // of the dust at the tips, away from the middle
	double turn_rate;

	TidalShape(const CelestialBody& victim, const CelestialBody& heavy)
	{
		const sf::Vector2f to_heavy = heavy.getPosition() - victim.getPosition();
		const double dist = std::max(std::hypot(to_heavy.x, to_heavy.y), 0.1f);
		inward = to_heavy / static_cast<float>(dist);
		if (victim.getTidalStretch() > 0.0)
		{
			const sf::Vector2f tip(std::cos(victim.getTidalAngle()), std::sin(victim.getTidalAngle()));
			inward = tip.x * inward.x + tip.y * inward.y < 0.0f ? -tip : tip;
		}
		side = sf::Vector2f(-inward.y, inward.x);
		turn_rate = turnRate(victim, heavy);
		radius = victim.getRadius();
		length = 1.0 + victim.getTidalStretch();
		width = 1.0 / std::sqrt(length);
		speed = STREAM_SPEED * std::sqrt(G * victim.getMass() / radius);
	}

	// Speed sideways, across and start in radii: three quarters narrower where the pull of
	// the victim begins to count again.
	double narrowing(double across, double start) const { return -0.75 * across * speed / (STREAM_FREE_RADIUS - start); }

	// Velocity from turning along with the victim.
	sf::Vector2f turning(sf::Vector2f offset) const
	{
		return { static_cast<float>(-offset.y * turn_rate), static_cast<float>(offset.x * turn_rate) };
	}

	// Place and velocity of something, compared with the victim.
	struct Part { sf::Vector2f offset, velocity; };

	// A dust particle of the debris. It fills the stretched shape, fewer and closer together
	// towards the tips, where it moves like the streams that began there.
	// place: random, -1 to 1. disc: random_vector(1). scatter: random velocity.
	Part dust(double place, sf::Vector2f disc, sf::Vector2f scatter) const
	{
		const double out = place * std::pow(std::abs(place), BREAKUP_DENSER_MIDDLE); // -1 to 1, from tip to tip
		const double across = disc.x / std::sqrt(std::max(std::hypot(disc.x, disc.y), 1e-6f)); // evenly over a disc
		const double off = 0.85 * across * width * (1.0 - 0.75 * out * out); // dust is drawn larger than its place
		const float flow = static_cast<float>(std::abs(out)); // 0 in the middle, 1 at the tips

		const sf::Vector2f offset = static_cast<float>(out * length * radius) * inward + static_cast<float>(off * radius) * side;
		return { offset, turning(offset) + static_cast<float>(out * speed) * inward
			+ flow * static_cast<float>(narrowing(off, flow * length)) * side
			+ (1.0f - flow) * scatter };
	}

	// A solid piece of the debris, inside the outline. The velocity depends on place only, so that
	// pieces at opposite places keep the momentum.
	// place: -1 to 1, from tip to tip. across: random, -1 to 1.
	Part piece(double place, double across, double piece_radius) const
	{
		const double half_width = width * radius * std::sqrt(1.0 - place * place);
		const sf::Vector2f out = static_cast<float>(place * std::max(length * radius - piece_radius, 0.0)) * inward;
		return { out + static_cast<float>(across * std::max(half_width - piece_radius, 0.0)) * side,
			turning(out) + static_cast<float>(place * BREAKUP_SPEED * speed) * inward };
	}
};
