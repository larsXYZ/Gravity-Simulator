#include "shape_batch.h"

#include <algorithm>
#include <cmath>
#include "HeatSim.h"
#include "diagnostics.h"
#include "test_mode.h"
#include "world_look.h"

namespace
{
	// The texture about worlds, as in body.frag: first the waves of all patterns, then for each world
	// its average colour, its pattern, three texels for each layer or one for each band, and the last ones for its clouds or its outline.
	constexpr unsigned WORLD_TEXTURE_SIZE = 512;
	constexpr std::size_t ROW_BYTES = WORLD_TEXTURE_SIZE * 4;
	constexpr std::size_t PATTERN_ROWS = 2, WORLD_BYTES = 32 * 4;
	constexpr int MOST_WORLDS = static_cast<int>((WORLD_TEXTURE_SIZE - PATTERN_ROWS) * ROW_BYTES / WORLD_BYTES);
	static_assert(WorldPatterns::COUNT * WorldPatterns::WAVES * 4 <= PATTERN_ROWS * ROW_BYTES);
	static_assert((2 + 3 * WorldLook::MOST_LAYERS) * 4 + Outline::BUMPS + 4 <= WORLD_BYTES);

	// A number from -4 to 4 in two bytes.
	int asWord(float value)
	{
		return static_cast<int>(std::clamp((value + 4.0f) / 8.0f, 0.0f, 1.0f) * 65535.0f + 0.5f);
	}

	// The colour of a square says which world it is.
	sf::Color numberAsColor(int world, double alpha)
	{
		return withAlpha(sf::Color(static_cast<sf::Uint8>(world % 256), static_cast<sf::Uint8>(world / 256), 0), alpha);
	}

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
	if (!shaded)
		return;
	if (!worldTexture.create(WORLD_TEXTURE_SIZE, WORLD_TEXTURE_SIZE))
	{
		shaded = false;
		diag::warn("Graphics", "Planets and explosions are drawn plainly: no texture for them");
		return;
	}
	std::vector<sf::Uint8> patterns = WorldPatterns::texels();
	patterns.resize(PATTERN_ROWS * ROW_BYTES);
	worldTexture.update(patterns.data(), WORLD_TEXTURE_SIZE, PATTERN_ROWS, 0, 0);
	shader.setUniform("worlds", worldTexture);
}

void ShapeBatch::begin(const sf::RenderTarget& target)
{
	const sf::View& view = target.getView();
	visible = { view.getCenter() - view.getSize() / 2.0f, view.getSize() };
	pixel = view.getSize().x / (static_cast<float>(target.getSize().x) * view.getViewport().width);
	setOpacity(1.0, 1.0);
	vertices.clear();
	worldTexels.clear();
	worldCount = 0;
	vertices.setPrimitiveType(shaded ? sf::Quads : sf::Triangles);
}

void ShapeBatch::end(sf::RenderTarget& target)
{
	if (worldCount > 0)
	{
		const std::size_t rows = (worldTexels.size() + ROW_BYTES - 1) / ROW_BYTES;
		worldTexels.resize(rows * ROW_BYTES);
		worldTexture.update(worldTexels.data(), WORLD_TEXTURE_SIZE, static_cast<unsigned>(rows), 0, PATTERN_ROWS);
	}
	if (vertices.getVertexCount() > 0)
		target.draw(vertices, shaded ? sf::RenderStates(&shader) : sf::RenderStates::Default);
}

void ShapeBatch::add(Kind kind, const Place& place, double radius, sf::Color color)
{
	addShape(kind, place, radius, color, 1.0f);
}

// reach: how far the shape goes, compared with the radius
void ShapeBatch::addShape(Kind kind, const Place& place, double radius, sf::Color color, float shapeReach)
{
	color.a = static_cast<sf::Uint8>(std::lround(color.a * (kind == GLOW ? glowOpacity : solidOpacity)));
	if (color.a == 0 || !(radius > 0.0) || !std::isfinite(radius))
		return;
	const auto r = static_cast<float>(radius);
	const float reach = (r * shapeReach + 2.0f * pixel) * place.stretch;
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
	const float half = kind == GLOW ? 1.0f : shapeReach + 1.5f * pixel * place.stretch / r;
	const float turn = place.stretchAngle - place.lightAngle;
	const float tc = std::cos(turn), ts = std::sin(turn);
	for (const sf::Vector2f corner : { sf::Vector2f(-half, -half), sf::Vector2f(half, -half), sf::Vector2f(half, half), sf::Vector2f(-half, half) })
		vertices.append(sf::Vertex(toWorld(corner), color,
			{ tc * corner.x - ts * corner.y + kindOffset(kind), ts * corner.x + tc * corner.y }));
}

void ShapeBatch::addWorld(const Place& place, double radius, const WorldLook& look, float detail, const Outline& outline, double alpha)
{
	worldAdded = false;
	if (!shaded || worldCount >= MOST_WORLDS)
	{
		add(DISC, place, radius, withAlpha(look.average, alpha));
		return;
	}
	// The seas do not turn with the light.
	Place still = place;
	still.lightAngle = 0.0f;
	const std::size_t before = vertices.getVertexCount();
	addShape(WORLD, still, radius, numberAsColor(worldCount, alpha), outline.reach());
	if (vertices.getVertexCount() == before)
		return; // not in view

	worldTexels.resize((worldCount + 1) * WORLD_BYTES);
	sf::Uint8* texel = &worldTexels[worldCount * WORLD_BYTES];
	const auto put = [&texel](int r, int g, int b, int a)
	{
		for (const int v : { r, g, b, a })
			*texel++ = static_cast<sf::Uint8>(v);
	};
	put(look.average.r, look.average.g, look.average.b, static_cast<int>(std::lround(std::clamp(detail, 0.0f, 1.0f) * 255.0f)));
	const bool banded = look.bandCount > 0;
	put(look.pattern, banded ? look.bandCount : look.layerCount, !outline.isRound() ? 255 : banded ? 2 : look.hasClouds() ? 1 : 0, look.speckCount);
	if (look.speckCount > 0) // then there are no layers to see
	{
		put(look.speckColor.r, look.speckColor.g, look.speckColor.b, look.speckColor.a);
		const auto byte = [](float part) { return static_cast<int>(part * 255.0f + 0.5f); };
		for (int i = 0; i < look.speckCount; ++i)
			put(byte(0.5f + 0.5f * look.specks[i].x), byte(0.5f + 0.5f * look.specks[i].y), byte(look.specks[i].radius), 0);
	}
	else if (banded)
		for (int i = 0; i < look.bandCount; ++i)
		{
			const int from = asWord(look.bands[i].from);
			put(look.bands[i].brightness + 128, 0, from / 256, from % 256);
		}
	else for (int i = 0; i < look.layerCount; ++i)
	{
		const WorldLayer& layer = look.layers[i];
		const int level = asWord(layer.level), pole = asWord(layer.pole);
		put(layer.color.r, layer.color.g, layer.color.b, 255);
		put(layer.ice.r, layer.ice.g, layer.ice.b, 255);
		put(level / 256, level % 256, pole / 256, pole % 256);
	}
	if (!outline.isRound())
	{
		texel = &worldTexels[(worldCount + 1) * WORLD_BYTES - Outline::BUMPS - 4];
		const auto bump = [&](int i) { return static_cast<int>(outline.bumps[i] * 508.0f + 128.5f); }; // up to a quarter
		for (int i = 0; i < Outline::BUMPS; i += 4)
			put(bump(i), bump(i + 1), bump(i + 2), bump(i + 3));
		const auto angle = [](double a) { return asWord(static_cast<float>(a > PI ? a - 2 * PI : a < -PI ? a + 2 * PI : a)); };
		const int turn = angle(outline.turn), byLight = angle(outline.turn - place.lightAngle);
		put(turn / 256, turn % 256, byLight / 256, byLight % 256);
	}
	else if (look.hasClouds() || banded) // only lumpy bodies have an outline, and they have neither
	{
		texel = &worldTexels[(worldCount + 1) * WORLD_BYTES - Outline::BUMPS - 4];
		const int level = asWord(look.cloudLevel), turn = asWord(look.cloudTurn);
		put(look.cloudColor.r, look.cloudColor.g, look.cloudColor.b, look.cloudColor.a);
		put(level / 256, level % 256, turn / 256, turn % 256);
	}
	++worldCount;
	worldAdded = true;
}

void ShapeBatch::addOnWorld(Kind kind, const Place& place, double radius, const Outline& outline, double alpha)
{
	if (worldAdded)
		addShape(kind, place, radius, numberAsColor(worldCount - 1, alpha), outline.reach());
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
	const auto append = [&](int i) { vertices.append(sf::Vertex(corners[i], withAlpha(colors[i], colors[i].a * solidOpacity), { kindOffset(PLAIN), 0.0f })); };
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
	add(DISC, place, radius, color);
	if (shaded)
		add(CORE, place, radius, withAlpha(sf::Color::White, 255.0 * coreBrightness));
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
