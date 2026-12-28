#pragma once
#include <SFML/Graphics.hpp>
#include <functional>
#include <unordered_map>
#include <vector>
#include "BloomEffect.h"
#include "shape_batch.h"
#include "sim_objects/celestial_body.h"

// Draws all bodies. It only reads the simulation.
class BodyRenderer
{
public:
	explicit BodyRenderer(ShapeBatch& batch) : shapes(batch) {}

	void draw(sf::RenderTarget& target, const std::vector<CelestialBody>& bodies);
	// After bloom, so that they stay dark, and are not bent themselves.
	// fallingInto: how much matter falls into a black hole now, 0 to 1.
	void drawBlackHoles(sf::RenderTarget& target, const std::vector<CelestialBody>& bodies, const std::function<double(const CelestialBody&)>& fallingInto);
	// The black holes that bend the picture.
	[[nodiscard]] std::vector<BloomEffect::Lens> findLenses(const std::vector<CelestialBody>& bodies, const sf::View& view, sf::Vector2u windowSize) const;

private:
	struct Light
	{
		sf::Vector2f position;
		double radius;
		double strength;
	};

	static ShapeBatch::Place placeOf(const CelestialBody& body);
	void findLights(const std::vector<CelestialBody>& bodies);
	float nightStrength(const CelestialBody& body, float& lightAngle) const;

	void addWorld(const CelestialBody& body);
	void addStar(const CelestialBody& body);
	void addRemnant(const CelestialBody& body);
	void addInflow(const CelestialBody& hole, double amount);
	void addPulsarBeams(const CelestialBody& body);
	void addMagnetarGlow(const CelestialBody& body);
	void addIndustry(const CelestialBody& body);
	void addCityLights(const CelestialBody& body);
	void addStations(const CelestialBody& body);
	[[nodiscard]] double drawnRadius(const CelestialBody& body) const;

	ShapeBatch& shapes;
	std::vector<Light> lights;
	std::unordered_map<int, double> inflow, nextInflow; // brightness of the disc, by body id
};
