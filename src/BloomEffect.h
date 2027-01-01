#pragma once
#include <SFML/Graphics.hpp>
#include <vector>

class BloomEffect
{
	sf::Shader brightExtract;
	sf::Shader blur;
	sf::Shader combine;

	sf::RenderTexture sceneTexture;
	sf::RenderTexture brightTexture;
	sf::RenderTexture blurTempA;
	sf::RenderTexture blurTempB;
	sf::RenderTexture exactTexture; // these two are made when first needed
	sf::RenderTexture exactGlow;
	bool exactUsed = false;

	// Glow of a picture, from its bright parts. Leaves it in `result`.
	void makeGlow(const sf::Texture& picture, sf::RenderTexture& result, float threshold, int passes);

	bool available = false;
	unsigned int width = 0;
	unsigned int height = 0;

public:
	static constexpr unsigned int ANTIALIASING = 4; // samples per pixel, for everything drawn without body.frag

	// A black hole on the screen, in pixels. It bends the picture up to LENS_REACH radii around it.
	struct Lens
	{
		sf::Vector2f center;
		float radius;
	};
	static constexpr std::size_t MAX_LENSES = 16; // as in bloom_combine.frag
	static constexpr float LENS_REACH = 6.0f;

	bool init(unsigned int w, unsigned int h);
	void resize(unsigned int w, unsigned int h);
	[[nodiscard]] bool isAvailable() const noexcept { return available; }

	// Get the scene texture to draw into (instead of drawing to the window)
	sf::RenderTexture& getSceneTarget() { return sceneTexture; }

	// For what black holes must not bend, on black, in frames where it is also in the scene.
	// The scene must then start out transparent, and drawing this into it must not add to its alpha.
	sf::RenderTexture& getExactTarget();

	// Draw the final result onto the window or another target of this size: scene, glow (unless switched off) and bending
	void apply(sf::RenderTarget& window, const std::vector<Lens>& lenses, bool glow, float threshold = 0.7f, float intensity = 0.7f, int passes = 2);
};
