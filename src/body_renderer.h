#pragma once
#include <SFML/Graphics.hpp>
#include <functional>
#include <unordered_map>
#include <vector>
#include "BloomEffect.h"
#include "Effect.h"
#include "shape_batch.h"
#include "sim_objects/celestial_body.h"

class Land;
struct Outline;

// Draws all bodies. It only reads the simulation.
class BodyRenderer
{
public:
	explicit BodyRenderer(ShapeBatch& batch) : shapes(batch) {}

	void draw(sf::RenderTarget& target, const std::vector<CelestialBody>& bodies);
	void drawTornBodies(sf::RenderTarget& target, const std::vector<TornBodyFade>& torn);
	// After bloom, so that they stay dark, and are not bent themselves.
	void drawBlackHoles(sf::RenderTarget& target, const std::vector<CelestialBody>& bodies);
	// Once per frame, however often they are drawn: their discs come and go.
	// fallingInto: how much matter falls into a black hole now, 0 to 1.
	void updateInflow(const std::vector<CelestialBody>& bodies, const std::function<double(const CelestialBody&)>& fallingInto);
	// The black holes that bend the picture.
	[[nodiscard]] std::vector<BloomEffect::Lens> findLenses(const std::vector<CelestialBody>& bodies, const sf::View& view, sf::Vector2u windowSize) const;

private:
	struct Light
	{
		sf::Vector2f position;
		double radius;
		double strength;
	};

	// Where the pieces of one torn body are, sorted along the direction in which they are spread
	// out most, so that only the near ones need to be looked at.
	struct TornBody
	{
		bool alongY = false;
		std::vector<float> along, across;
	};

	void addBody(const CelestialBody& body);
	static ShapeBatch::Place placeOf(const CelestialBody& body);
	void findPieces(const std::vector<CelestialBody>& bodies);
	double glowShare(int tornFrom, sf::Vector2f position, double reach) const;
	void findLights(const std::vector<CelestialBody>& bodies);
	float nightStrength(const CelestialBody& body, float& lightAngle) const;

	void addOpenedStars(const std::vector<CelestialBody>& bodies);
	void addWorld(const CelestialBody& body);
	void addCloud(const CelestialBody& body, double part);
	void addStar(const CelestialBody& body);
	void addRemnant(const CelestialBody& body);
	void addPulsarBeams(const CelestialBody& body);
	void addMagnetarGlow(const CelestialBody& body);
	void addIndustry(const CelestialBody& body, const Land& land, const Outline& outline);
	void addCityLights(const CelestialBody& body, const Land& land, const Outline& outline);
	void addStations(const CelestialBody& body);
	[[nodiscard]] double drawnRadius(const CelestialBody& body) const;

	ShapeBatch& shapes;
	std::vector<Light> lights;
	std::unordered_map<int, TornBody> tornBodies; // by the id that the body had
	std::unordered_map<int, double> inflow; // brightness of the disc, by body id
};
