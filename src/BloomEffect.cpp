#include "BloomEffect.h"
#include <algorithm>
#include "diagnostics.h"
#include "test_mode.h"
#include "pixel_view.h"

bool BloomEffect::init(unsigned int w, unsigned int h)
{
	if (!sf::Shader::isAvailable() || testmode::shadersDisabled())
	{
		diag::warn("Bloom", "Bloom disabled: shaders not available");
		return false;
	}

	if (!brightExtract.loadFromFile(diag::resolveResourcePath("resources/shaders/bright_extract.frag"), sf::Shader::Fragment))
	{
		diag::warn("Bloom", "Bloom disabled: failed to load bright_extract.frag",
			diag::resolveResourcePath("resources/shaders/bright_extract.frag"));
		return false;
	}

	if (!blur.loadFromFile(diag::resolveResourcePath("resources/shaders/blur.frag"), sf::Shader::Fragment))
	{
		diag::warn("Bloom", "Bloom disabled: failed to load blur.frag",
			diag::resolveResourcePath("resources/shaders/blur.frag"));
		return false;
	}

	if (!combine.loadFromFile(diag::resolveResourcePath("resources/shaders/bloom_combine.frag"), sf::Shader::Fragment))
	{
		diag::warn("Bloom", "Bloom disabled: failed to load bloom_combine.frag",
			diag::resolveResourcePath("resources/shaders/bloom_combine.frag"));
		return false;
	}

	resize(w, h);
	available = true;
	diag::info("Bloom", "Initialized " + std::to_string(w) + "x" + std::to_string(h));
	return true;
}

void BloomEffect::resize(unsigned int w, unsigned int h)
{
	if (w == width && h == height)
		return;

	width = w;
	height = h;

	// Scene at full resolution
	const unsigned int samples = std::min(ANTIALIASING, sf::RenderTexture::getMaximumAntialiasingLevel());
	const bool sceneOk = sceneTexture.create(w, h, sf::ContextSettings(0, 0, samples));
	sceneTexture.setSmooth(true);

	// Bloom textures at half resolution for performance + wider blur
	unsigned int bw = w / 2;
	unsigned int bh = h / 2;
	const bool brightOk = brightTexture.create(bw, bh);
	brightTexture.setSmooth(true);
	const bool tempAOk = blurTempA.create(bw, bh);
	blurTempA.setSmooth(true);
	const bool tempBOk = blurTempB.create(bw, bh);
	blurTempB.setSmooth(true);

	if (!sceneOk || !brightOk || !tempAOk || !tempBOk)
		diag::warn("Bloom", "Failed to create bloom render textures",
			std::to_string(w) + "x" + std::to_string(h));
}

sf::RenderTexture& BloomEffect::getExactTarget()
{
	const sf::Vector2u size(width, height);
	if (exactTexture.getSize() != size)
	{
		// As smooth as the scene, because the two are subtracted.
		const unsigned int samples = std::min(ANTIALIASING, sf::RenderTexture::getMaximumAntialiasingLevel());
		const bool exactOk = exactTexture.create(width, height, sf::ContextSettings(0, 0, samples));
		exactTexture.setSmooth(true);
		const bool glowOk = exactGlow.create(width / 2, height / 2);
		exactGlow.setSmooth(true);
		if (!exactOk || !glowOk)
			diag::warn("Bloom", "Failed to create render textures for the layers",
				std::to_string(width) + "x" + std::to_string(height));
	}
	exactUsed = true;
	return exactTexture;
}

void BloomEffect::makeGlow(const sf::Texture& picture, sf::RenderTexture& result, float threshold, int passes)
{
	const unsigned int bw = width / 2;
	const unsigned int bh = height / 2;

	// Extract bright pixels
	sf::RenderTexture& bright = passes > 0 ? brightTexture : result;
	brightExtract.setUniform("texture", picture);
	brightExtract.setUniform("threshold", threshold);
	bright.clear(sf::Color::Black);
	sf::Sprite sprite(picture);
	sprite.setScale(static_cast<float>(bw) / width, static_cast<float>(bh) / height);
	bright.draw(sprite, &brightExtract);
	bright.display();

	// Gaussian blur, across and down
	const auto blurInto = [&](const sf::RenderTexture& from, sf::RenderTexture& to, sf::Glsl::Vec2 direction)
	{
		blur.setUniform("texture", from.getTexture());
		blur.setUniform("direction", direction);
		to.clear(sf::Color::Black);
		to.draw(sf::Sprite(from.getTexture()), &blur);
		to.display();
	};
	for (int i = 0; i < passes; i++)
	{
		blurInto(i == 0 ? bright : result, blurTempA, sf::Glsl::Vec2(1.0f / bw, 0.0f));
		blurInto(blurTempA, result, sf::Glsl::Vec2(0.0f, 1.0f / bh));
	}
}

void BloomEffect::apply(sf::RenderTarget& window, const std::vector<Lens>& lenses, bool glow, float threshold, float intensity, int passes)
{
	sceneTexture.display();
	if (!glow)
	{
		intensity = 0.0f;
		passes = 0;
	}
	makeGlow(sceneTexture.getTexture(), blurTempB, threshold, passes);

	combine.setUniform("hasExact", exactUsed);
	if (exactUsed)
	{
		if (glow)
			makeGlow(exactTexture.getTexture(), exactGlow, threshold, passes);
		combine.setUniform("exact", exactTexture.getTexture());
		combine.setUniform("exactGlow", exactGlow.getTexture());
		exactUsed = false;
	}

	// Combine scene + bloom and draw to window
	combine.setUniform("scene", sceneTexture.getTexture());
	combine.setUniform("bloom", blurTempB.getTexture());
	combine.setUniform("bloomIntensity", intensity);
	combine.setUniform("size", sf::Glsl::Vec2(static_cast<float>(width), static_cast<float>(height)));
	combine.setUniform("lensCount", static_cast<int>(lenses.size()));
	if (!lenses.empty())
	{
		std::vector<sf::Glsl::Vec3> places;
		for (const Lens& lens : lenses)
			places.emplace_back(lens.center.x, height - lens.center.y, lens.radius);
		combine.setUniformArray("lenses", places.data(), places.size());
	}

	// Draw to window in default view (pixel coordinates)
	sf::View origView = window.getView();
	window.setView(pixelView(window));

	sf::Sprite finalSprite(sceneTexture.getTexture());
	window.draw(finalSprite, &combine);

	window.setView(origView);
}
