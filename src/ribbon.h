#pragma once
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

// Adds a line of even width through n points to the vertices of a sf::TriangleStrip, only where
// it is in view. Several ribbons fit in one strip. pointAt(i) gives a position, colorAt(i) a colour.
template <typename PointAt, typename ColorAt>
void appendRibbon(std::vector<sf::Vertex>& strip, std::size_t n, float halfWidth, const sf::FloatRect& view, PointAt pointAt, ColorAt colorAt)
{
	const auto unit = [](sf::Vector2f v)
	{
		// The same as std::hypot, and much faster.
		const auto length = static_cast<float>(std::sqrt(static_cast<double>(v.x) * v.x + static_cast<double>(v.y) * v.y));
		return length > 0.0f ? v / length : sf::Vector2f(0.0f, 0.0f);
	};
	const float left = view.left - 2 * halfWidth, right = view.left + view.width + 2 * halfWidth;
	const float top = view.top - 2 * halfWidth, bottom = view.top + view.height + 2 * halfWidth;
	const auto inView = [&](sf::Vector2f a, sf::Vector2f b)
	{
		return std::max(a.x, b.x) >= left && std::min(a.x, b.x) <= right && std::max(a.y, b.y) >= top && std::min(a.y, b.y) <= bottom;
	};

	bool wasSeen = false; // the part that ends at this point
	sf::Vector2f before, after; // directions of the parts on both sides of it
	for (std::size_t i = 0; i < n; ++i)
	{
		const sf::Vector2f p = pointAt(i);
		const bool isSeen = i + 1 < n && inView(p, pointAt(i + 1));
		if (isSeen || wasSeen)
		{
			before = wasSeen ? after : i > 0 ? unit(p - pointAt(i - 1)) : sf::Vector2f(0.0f, 0.0f);
			after = i + 1 < n ? unit(pointAt(i + 1) - p) : before;
			sf::Vector2f along = unit(before + after);
			if (along == sf::Vector2f(0.0f, 0.0f))
				along = after;
			const sf::Vector2f side(-along.y * halfWidth, along.x * halfWidth);
			static const sf::Vertex blank; // copied, because making a sf::Vertex takes long: that is code in a DLL
			sf::Vertex vertex = blank;
			vertex.color = colorAt(i);
			vertex.position = p + side;
			if (!wasSeen && !strip.empty())
			{
				strip.push_back(sf::Vertex(strip.back())); // jump from the last part, without area
				strip.push_back(vertex);
			}
			strip.push_back(vertex);
			vertex.position = p - side;
			strip.push_back(vertex);
		}
		wasSeen = isSeen;
	}
}
