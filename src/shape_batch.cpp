#include "shape_batch.h"

#include <algorithm>
#include <cmath>
#include "HeatSim.h"
#include "diagnostics.h"
#include "test_mode.h"

namespace
{
	// How a kind is told to body.frag.
	float kindOffset(int kind)
	{
		return 16.0f * static_cast<float>(kind);
	}

	// A glow of triangles, for the batch without shaders.
	template <typename ToWorld>
	void appendGlow(sf::VertexArray& triangles, ToWorld toWorld, sf::Color color)
	{
		constexpr int RINGS = 8, CORNERS = 48;
		const auto point = [&](int ring, int corner)
		{
			const float distance = static_cast<float>(ring) / RINGS;
			const float angle = static_cast<float>(2 * PI * corner / CORNERS);
			return sf::Vertex(toWorld(distance * sf::Vector2f(std::cos(angle), std::sin(angle))),
				withAlpha(color, color.a * glow_strength(distance)));
		};
		for (int corner = 0; corner < CORNERS; ++corner)
			for (int ring = 0; ring < RINGS; ++ring)
			{
				const sf::Vertex a = point(ring, corner), b = point(ring + 1, corner);
				const sf::Vertex c = point(ring + 1, corner + 1), d = point(ring, corner + 1);
				for (const sf::Vertex& v : { a, b, c, a, c, d })
					triangles.append(v);
			}
	}

	// A flat ring of triangles.
	template <typename ToWorld>
	void appendBand(sf::VertexArray& triangles, ToWorld toWorld, float inner, sf::Color innerColor, float outer, sf::Color outerColor)
	{
		constexpr int CORNERS = 96;
		const auto point = [&](int corner, float distance, sf::Color color)
		{
			const float angle = static_cast<float>(2 * PI * corner / CORNERS);
			return sf::Vertex(toWorld(distance * sf::Vector2f(std::cos(angle), std::sin(angle))), color);
		};
		for (int i = 0; i < CORNERS; ++i)
		{
			const sf::Vertex a = point(i, inner, innerColor), b = point(i, outer, outerColor);
			const sf::Vertex c = point(i + 1, outer, outerColor), d = point(i + 1, inner, innerColor);
			for (const sf::Vertex& v : { a, b, c, a, c, d })
				triangles.append(v);
		}
	}
}

void ShapeBatch::init()
{
	if (!sf::Shader::isAvailable() || testmode::shadersDisabled())
		return; // BloomEffect reports it
	const std::string path = diag::resolveResourcePath("resources/shaders/body.frag");
	shaded = shader.loadFromFile(path, sf::Shader::Fragment);
	if (!shaded)
		diag::warn("Graphics", "Planets and explosions are drawn plainly: failed to load body.frag", path);
}

void ShapeBatch::begin(const sf::RenderTarget& target)
{
	const sf::View& view = target.getView();
	visible = { view.getCenter() - view.getSize() / 2.0f, view.getSize() };
	pixel = view.getSize().x / (static_cast<float>(target.getSize().x) * view.getViewport().width);
	vertices.clear();
	vertices.setPrimitiveType(shaded ? sf::Quads : sf::Triangles);
}

void ShapeBatch::end(sf::RenderTarget& target)
{
	if (vertices.getVertexCount() > 0)
		target.draw(vertices, shaded ? sf::RenderStates(&shader) : sf::RenderStates::Default);
}

void ShapeBatch::add(Kind kind, const Place& place, double radius, sf::Color color)
{
	if (color.a == 0 || !(radius > 0.0) || !std::isfinite(radius))
		return;
	const auto r = static_cast<float>(radius);
	const float reach = (r + 2.0f * pixel) * place.stretch;
	if (!visible.intersects({ place.position - sf::Vector2f(reach, reach), { 2 * reach, 2 * reach } }))
		return;

	const float c = std::cos(place.stretchAngle), s = std::sin(place.stretchAngle);
	const auto toWorld = [&](sf::Vector2f p)
	{
		p = { p.x * r * place.stretch, p.y * r / std::sqrt(place.stretch) };
		return place.position + sf::Vector2f(c * p.x - s * p.y, s * p.x + c * p.y);
	};

	if (!shaded)
	{
		if (kind == GLOW)
			appendGlow(vertices, toWorld, color);
		else if (kind == RING)
			appendBand(vertices, toWorld, 0.9f, withAlpha(color, 0), 1.0f, color);
		else if (kind == INFLOW)
			appendBand(vertices, toWorld, INFLOW_INNER_EDGE, withAlpha(color, 0.6 * color.a), 0.65f, withAlpha(color, 0)); // about as strong as the curve in body.frag
		else
		{
			const int corners = std::clamp(static_cast<int>(3.0f * std::sqrt(r / pixel)) * 4, 12, 160);
			const auto corner = [&](int i)
			{
				const float angle = static_cast<float>(2 * PI * i / corners);
				return sf::Vertex(toWorld({ std::cos(angle), std::sin(angle) }), color);
			};
			for (int i = 0; i < corners; ++i)
			{
				vertices.append(sf::Vertex(place.position, color));
				vertices.append(corner(i));
				vertices.append(corner(i + 1));
			}
		}
		return;
	}

	// Discs need room for the smooth edge.
	const float half = kind == GLOW ? 1.0f : 1.0f + 1.5f * pixel * place.stretch / r;
	const float turn = place.stretchAngle - place.lightAngle;
	const float tc = std::cos(turn), ts = std::sin(turn);
	for (const sf::Vector2f corner : { sf::Vector2f(-half, -half), sf::Vector2f(half, -half), sf::Vector2f(half, half), sf::Vector2f(-half, half) })
		vertices.append(sf::Vertex(toWorld(corner), color,
			{ tc * corner.x - ts * corner.y + kindOffset(kind), ts * corner.x + tc * corner.y }));
}

double ShapeBatch::shareOfScreen(sf::Vector2f position, double radius) const
{
	const auto r = static_cast<float>(radius);
	sf::FloatRect seen;
	if (!sf::FloatRect(position.x - r, position.y - r, 2 * r, 2 * r).intersects(visible, seen))
		return 0.0;
	return static_cast<double>(seen.width) * seen.height / (static_cast<double>(visible.width) * visible.height);
}

void ShapeBatch::addPlain(const sf::Vector2f (&corners)[4], const sf::Color (&colors)[4])
{
	const auto append = [&](int i) { vertices.append(sf::Vertex(corners[i], colors[i], { kindOffset(PLAIN), 0.0f })); };
	if (shaded)
		for (int i : { 0, 1, 2, 3 }) append(i);
	else
		for (int i : { 0, 1, 2, 0, 2, 3 }) append(i);
}

void ShapeBatch::addSquare(sf::Vector2f center, float halfWidth, float halfHeight, float angle, sf::Color color)
{
	const sf::Vector2f x = halfWidth * sf::Vector2f(std::cos(angle), std::sin(angle));
	const sf::Vector2f y = halfHeight * sf::Vector2f(-std::sin(angle), std::cos(angle));
	addPlain({ center - x - y, center + x - y, center + x + y, center - x + y }, { color, color, color, color });
}

// Paler in the middle, like a bright light.
void ShapeBatch::addHotDisc(const Place& place, double radius, sf::Color color, double coreBrightness)
{
	if (!shaded)
		coreBrightness = 1.0; // a plain, opaque disc
	add(HOT_DISC, place, radius, withAlpha(color, 255.0 * coreBrightness));
}

void ShapeBatch::addShine(const Place& place, double temperature, double radius, sf::Color color, double brightness, const GlowShare& share)
{
	if (!std::isfinite(temperature) || temperature < 700.0)
		return;

	const auto addGlow = [&](double reach, double alpha)
	{
		add(GLOW, place, reach, withAlpha(color, brightness * (share ? alpha * share(reach) : alpha)));
	};

	// Seen from far away
	if (temperature > 4000.0)
		addGlow(std::cbrt(temperature / 1000.0) * std::sqrt(radius) * 11.0, 55.0 * smoothstep(4000.0, 5000.0, temperature));
	// Around the body
	if (temperature > 2000.0)
	{
		const double strength = std::clamp((temperature - 2000.0) / 5000.0, 0.0, 1.0);
		addGlow(radius * (2.2 + strength * 2.2), 200.0 * strength);
	}
	// Close to the surface
	add(GLOW, place, radius * 1.4, withAlpha(color, brightness * 255.0 * std::clamp((temperature - 700.0) / 800.0, 0.0, 1.0)));
}
