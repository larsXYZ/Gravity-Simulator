#include "Effect.h"

#include <algorithm>
#include <cmath>
#include "HeatSim.h"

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
		const sf::FloatRect& screen = shapes.visibleArea();
		double light = 0.0;
		for (const auto& explosion : explosions)
		{
			const double strength = flashStrength(explosion);
			const auto radius = static_cast<float>(FLASH_REACH * explosion.size);
			const sf::FloatRect square(explosion.position.x - radius, explosion.position.y - radius, 2 * radius, 2 * radius);
			sf::FloatRect seen;
			if (strength > 0.0 && square.intersects(screen, seen))
				light += 0.5 * strength * seen.width * seen.height / (screen.width * screen.height);
		}
		return light > FLASH_LIMIT ? FLASH_LIMIT / light : 1.0;
	}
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
