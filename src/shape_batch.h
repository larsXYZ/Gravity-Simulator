#pragma once
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <functional>

// Discs, glows and rings, collected as squares and drawn at once by body.frag, so
// edges are smooth at any zoom. Without shaders they are made of triangles.
class ShapeBatch
{
public:
	// The same numbers as in body.frag.
	enum Kind { DISC, GLOW, NIGHT, DAY_DISC, HOT_DISC, RING, INFLOW, PLAIN };
	static constexpr float INFLOW_INNER_EDGE = 0.25f; // of its radius

	struct Place
	{
		sf::Vector2f position;
		float lightAngle = 0.0f;
		float stretch = 1.0f; // length along stretchAngle; the width shrinks with it
		float stretchAngle = 0.0f;
	};

	void init();
	void begin(const sf::RenderTarget& target);
	void end(sf::RenderTarget& target);

	void add(Kind kind, const Place& place, double radius, sf::Color color);
	void addPlain(const sf::Vector2f (&corners)[4], const sf::Color (&colors)[4]);
	void addSquare(sf::Vector2f center, float halfWidth, float halfHeight, float angle, sf::Color color);
	void addHotDisc(const Place& place, double radius, sf::Color color, double coreBrightness);
	// Which part of a glow of this reach is drawn, for what shares it with others.
	using GlowShare = std::function<double(double reach)>;
	// The light around something hot.
	void addShine(const Place& place, double temperature, double radius, sf::Color color, double brightness = 1.0, const GlowShare& share = {});

	[[nodiscard]] bool isShaded() const noexcept { return shaded; }
	[[nodiscard]] const sf::FloatRect& visibleArea() const noexcept { return visible; }
	// The part of the picture that is covered by the square around a shape.
	[[nodiscard]] double shareOfScreen(sf::Vector2f position, double radius) const;
	[[nodiscard]] float pixelSize() const noexcept { return pixel; } // in the world

private:
	sf::Shader shader;
	bool shaded = false;
	sf::VertexArray vertices;
	sf::FloatRect visible;
	float pixel = 1.0f;
};

inline float smoothstep(double from, double to, double value)
{
	const double t = std::clamp((value - from) / (to - from), 0.0, 1.0);
	return static_cast<float>(t * t * (3.0 - 2.0 * t));
}

inline sf::Color withAlpha(sf::Color color, double alpha)
{
	color.a = static_cast<sf::Uint8>(std::clamp(std::lround(alpha), 0L, 255L));
	return color;
}
