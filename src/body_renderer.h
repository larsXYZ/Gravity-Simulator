#pragma once
#include <SFML/Graphics.hpp>
#include <vector>
#include "sim_objects/celestial_body.h"

// Draws all bodies. It only reads the simulation.
// Every body is a few squares, collected in one batch and drawn by body.frag, so
// edges are smooth at any zoom. Without shaders it draws plain discs of triangles.
class BodyRenderer
{
public:
	void init();
	void draw(sf::RenderTarget& target, const std::vector<CelestialBody>& bodies);
	// Drawn again after bloom, so that they stay dark.
	void drawBlackHoleDiscs(sf::RenderTarget& target, const std::vector<CelestialBody>& bodies);

private:
	enum Kind { DISC, GLOW, NIGHT, DAY_DISC, HOT_DISC, PLAIN }; // the same numbers as in body.frag

	struct Light
	{
		sf::Vector2f position;
		double radius;
		double strength;
	};

	struct Place
	{
		sf::Vector2f position;
		float lightAngle = 0.0f;
		float stretch = 1.0f; // length along stretchAngle; the width shrinks with it
		float stretchAngle = 0.0f;
	};

	static Place placeOf(const CelestialBody& body);
	void begin(const sf::RenderTarget& target);
	void end(sf::RenderTarget& target);
	void add(Kind kind, const Place& place, double radius, sf::Color color);
	void addPlain(const sf::Vector2f (&corners)[4], const sf::Color (&colors)[4]);
	void addSquare(sf::Vector2f center, float halfWidth, float halfHeight, float angle, sf::Color color);

	void findLights(const std::vector<CelestialBody>& bodies);
	float nightStrength(const CelestialBody& body, float& lightAngle) const;

	void addWorld(const CelestialBody& body);
	void addStar(const CelestialBody& body);
	void addRemnant(const CelestialBody& body);
	void addHotDisc(const Place& place, double radius, sf::Color color, double coreBrightness);
	void addShine(const Place& place, double temperature, double radius, sf::Color color);
	void addPulsarBeams(const CelestialBody& body);
	void addMagnetarGlow(const CelestialBody& body);
	void addIndustry(const CelestialBody& body);
	void addCityLights(const CelestialBody& body);
	void addStations(const CelestialBody& body);
	[[nodiscard]] double drawnRadius(const CelestialBody& body) const;

	sf::Shader shader;
	bool shaded = false;
	sf::VertexArray vertices;
	std::vector<Light> lights;
	sf::FloatRect visible;
	float pixel = 1.0f; // size of a pixel in the world
};
