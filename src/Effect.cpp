#include "Effect.h"

#include <algorithm>
#include <cmath>
#include "HeatSim.h"
#include "tidal_shape.h"

namespace
{
	constexpr int FLASH_LIFETIME = 12;
	constexpr double FLASH_REACH = 1.2;       // of the size of the explosion
	constexpr double FLASH_LIMIT = 0.25;     // how much of the brightness of the screen all flashes together may take

	double flashStrength(const Explosion& explosion)
	{
		const double left = 1.0 - static_cast<double>(explosion.age) / std::min(FLASH_LIFETIME, explosion.lifetime);
		return left > 0.0 ? 0.6 * left * left : 0.0;
	}

	// Many explosions at once, or one very close, must not turn the whole screen white.
	double flashDimming(const ShapeBatch& shapes, const std::vector<Explosion>& explosions)
	{
		double light = 0.0;
		for (const auto& explosion : explosions)
		{
			const double strength = flashStrength(explosion);
			if (strength > 0.0)
				light += 0.5 * strength * shapes.shareOfScreen(explosion.position, FLASH_REACH * explosion.size);
		}
		return light > FLASH_LIMIT ? FLASH_LIMIT / light : 1.0;
	}
}

void TornBodyFade::update(const CelestialBody* heavy, bool gravity, double timestep)
{
	age += timestep;
	if (heavy)
	{
		const sf::Vector2f line = heavy->getPosition() - body.getPosition();
		const double dist = std::max(std::hypot(line.x, line.y), 0.1f);
		if (gravity)
			body.setVelocity(body.getVelocity() + static_cast<float>(G * heavy->getMass() / (dist * dist * dist) * timestep) * line);
		body.followTide(body.getTidalStretch(), line, turnRate(body, *heavy), timestep);
	}
	body.setPosition(body.getPosition() + static_cast<float>(timestep) * body.getVelocity());
}

void drawExplosions(ShapeBatch& shapes, const std::vector<Explosion>& explosions)
{
	const double dimming = flashDimming(shapes, explosions);
	for (const auto& explosion : explosions)
	{
		const ShapeBatch::Place place{ explosion.position };
		const double left = 1.0 - explosion.progress();
		const double ring = 1.2 * explosion.size * (1.0 - std::pow(left, 1.6)); // slows down
		const double cloud = 0.4 * ring;

		shapes.add(ShapeBatch::GLOW, place, FLASH_REACH * explosion.size, withAlpha(sf::Color::White, 255.0 * dimming * flashStrength(explosion)));

		const double temperature = 1200.0 + 8000.0 * std::pow(left, 4.0);
		shapes.add(ShapeBatch::GLOW, place, cloud, withAlpha(heat_color(temperature), 210.0 * std::pow(left, 2.6)));
		shapes.add(ShapeBatch::GLOW, place, 0.6 * cloud, withAlpha(sf::Color(255, 252, 240), 255.0 * std::pow(left, 4.0)));
		shapes.add(ShapeBatch::RING, place, ring, withAlpha(sf::Color(220, 226, 255), 190.0 * std::pow(left, 1.2)));
	}
}

void drawStarshineFades(ShapeBatch& shapes, const std::vector<StarshineFade>& fades)
{
	for (const auto& fade : fades)
	{
		const double left = 1.0 - fade.progress();
		shapes.addShine({ fade.position }, fade.temperature, fade.radius, heat_color(fade.temperature), left * left);
	}
}
