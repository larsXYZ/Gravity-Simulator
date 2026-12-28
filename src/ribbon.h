#pragma once
#include <SFML/Graphics.hpp>
#include <cmath>
#include <cstddef>

// Adds a line of even width through n points to a sf::TriangleStrip. Several ribbons fit in
// one strip. pointAt(i) gives a position, colorAt(i) a colour.
template <typename PointAt, typename ColorAt>
void appendRibbon(sf::VertexArray& strip, std::size_t n, float halfWidth, PointAt pointAt, ColorAt colorAt)
{
	if (n < 2)
		return;
	const auto unit = [](sf::Vector2f v)
	{
		const float length = std::hypot(v.x, v.y);
		return length > 0.0f ? v / length : sf::Vector2f(0.0f, 0.0f);
	};
	sf::Vector2f before(0.0f, 0.0f);
	for (std::size_t i = 0; i < n; ++i)
	{
		const sf::Vector2f p = pointAt(i);
		const sf::Vector2f after = i + 1 < n ? unit(pointAt(i + 1) - p) : before;
		sf::Vector2f along = unit(before + after);
		if (along == sf::Vector2f(0.0f, 0.0f))
			along = after;
		const sf::Vector2f side(-along.y * halfWidth, along.x * halfWidth);
		const sf::Color color = colorAt(i);
		if (i == 0 && strip.getVertexCount() > 0)
		{
			strip.append(strip[strip.getVertexCount() - 1]); // jump from the last ribbon, without area
			strip.append(sf::Vertex(p + side, color));
		}
		strip.append(sf::Vertex(p + side, color));
		strip.append(sf::Vertex(p - side, color));
		before = after;
	}
}
