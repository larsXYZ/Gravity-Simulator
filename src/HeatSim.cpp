#include "HeatSim.h"

namespace
{
	struct ColorStep
	{
		double temperature;
		sf::Color color;
	};

	// Blackbody radiation: the colour of glowing matter depends on its temperature only.
	// Dark red, orange, white, blue-white; the same for worlds, dust and stars.
	const ColorStep HEAT_COLORS[] = {
		{ 700.0, { 95, 14, 0 } },
		{ 1000.0, { 165, 38, 0 } },
		{ 1600.0, { 255, 118, 0 } },
		{ 3000.0, { 255, 162, 60 } },
		{ 3700.0, { 255, 180, 107 } },
		{ 4500.0, { 255, 206, 146 } },
		{ 5500.0, { 255, 219, 186 } },
		{ 6500.0, { 255, 238, 222 } },
		{ 7200.0, { 255, 249, 251 } },
		{ 8000.0, { 240, 241, 255 } },
		{ 9000.0, { 227, 233, 255 } },
		{ 10000.0, { 214, 225, 255 } },
		{ 11000.0, { 207, 218, 255 } },
		{ 12000.0, { 200, 213, 255 } },
		{ 13000.0, { 191, 211, 255 } } };
}

sf::Color mix_colors(sf::Color from, sf::Color to, double amount)
{
	const auto channel = [amount](int a, int b) { return static_cast<sf::Uint8>(std::lround(a + (b - a) * amount)); };
	return { channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b), channel(from.a, to.a) };
}

sf::Color heat_color(double temp)
{
	if (!(temp > HEAT_COLORS[0].temperature))
		return HEAT_COLORS[0].color;
	for (std::size_t i = 1; i < std::size(HEAT_COLORS); ++i)
	{
		const ColorStep& a = HEAT_COLORS[i - 1];
		const ColorStep& b = HEAT_COLORS[i];
		if (temp < b.temperature)
			return mix_colors(a.color, b.color, (temp - a.temperature) / (b.temperature - a.temperature));
	}
	return std::end(HEAT_COLORS)[-1].color;
}

sf::Color heated_color(sf::Color own, double temp)
{
	return heated_color(own, temp, heat_color(temp));
}

sf::Color heated_color(sf::Color own, double temp, sf::Color hot)
{
	const double t = std::clamp((temp - 450.0) / (1100.0 - 450.0), 0.0, 1.0);
	return mix_colors(own, hot, t * t * (3.0 - 2.0 * t));
}

double calculate_cooling(double temp, double radius, double timestep)
{
	return timestep * (SBconst * radius * radius * temp);
}

double calculate_heating(double radius, double source_emitted_energy, double distance)
{
	return tempConstTwo * radius * radius * source_emitted_energy / distance;
}

float glow_strength(float distance)
{
	const float rest = std::max(0.0f, 1.0f - distance * distance);
	return rest * rest;
}

namespace
{
	constexpr unsigned int GLOW_TEXTURE_SIZE = 128;

	const sf::Texture& glowTexture()
	{
		// Never deleted: the graphics context is gone when static objects are destroyed.
		static const sf::Texture& texture = *[]
		{
			sf::Image image;
			image.create(GLOW_TEXTURE_SIZE, GLOW_TEXTURE_SIZE);
			for (unsigned int y = 0; y < GLOW_TEXTURE_SIZE; ++y)
				for (unsigned int x = 0; x < GLOW_TEXTURE_SIZE; ++x)
				{
					const float distance = std::hypot(x + 0.5f - GLOW_TEXTURE_SIZE / 2.0f, y + 0.5f - GLOW_TEXTURE_SIZE / 2.0f) / (GLOW_TEXTURE_SIZE / 2.0f);
					image.setPixel(x, y, sf::Color(255, 255, 255, static_cast<sf::Uint8>(std::lround(255 * glow_strength(distance)))));
				}
			auto* created = new sf::Texture;
			created->loadFromImage(image);
			created->setSmooth(true);
			return created;
		}();
		return texture;
	}
}

void render_shine(sf::RenderTarget& window, sf::Vector2f position, const sf::Color& col, double luminosity)
{
	if (!std::isfinite(luminosity) || luminosity <= 0.0 || col.a == 0) return;
	const auto radius = static_cast<float>(luminosity);
	const float size = GLOW_TEXTURE_SIZE;
	const sf::Vertex square[] = {
		{ position + sf::Vector2f(-radius, -radius), col, { 0, 0 } },
		{ position + sf::Vector2f(radius, -radius), col, { size, 0 } },
		{ position + sf::Vector2f(radius, radius), col, { size, size } },
		{ position + sf::Vector2f(-radius, radius), col, { 0, size } } };
	window.draw(square, 4, sf::Quads, &glowTexture());
}
