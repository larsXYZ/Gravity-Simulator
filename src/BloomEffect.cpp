#include "BloomEffect.h"
#include <algorithm>
#include "diagnostics.h"
#include "test_mode.h"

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

void BloomEffect::apply(sf::RenderWindow& window, float threshold, float intensity, int passes)
{
	sceneTexture.display();

	unsigned int bw = width / 2;
	unsigned int bh = height / 2;

	// Step 1: Extract bright pixels
	brightExtract.setUniform("texture", sceneTexture.getTexture());
	brightExtract.setUniform("threshold", threshold);

	brightTexture.clear(sf::Color::Black);
	sf::Sprite sceneSprite(sceneTexture.getTexture());
	sceneSprite.setScale(
		static_cast<float>(bw) / width,
		static_cast<float>(bh) / height
	);
	brightTexture.draw(sceneSprite, &brightExtract);
	brightTexture.display();

	// Step 2: Ping-pong gaussian blur
	sf::RenderTexture* src = &brightTexture;
	sf::RenderTexture* dst = &blurTempA;

	for (int i = 0; i < passes; i++)
	{
		// Horizontal blur
		blur.setUniform("texture", src->getTexture());
		blur.setUniform("direction", sf::Glsl::Vec2(1.0f / bw, 0.0f));
		dst->clear(sf::Color::Black);
		sf::Sprite s(src->getTexture());
		dst->draw(s, &blur);
		dst->display();

		// Vertical blur
		sf::RenderTexture* next = (dst == &blurTempA) ? &blurTempB : &blurTempA;
		blur.setUniform("texture", dst->getTexture());
		blur.setUniform("direction", sf::Glsl::Vec2(0.0f, 1.0f / bh));
		next->clear(sf::Color::Black);
		sf::Sprite s2(dst->getTexture());
		next->draw(s2, &blur);
		next->display();

		src = next;
		dst = (src == &blurTempA) ? &blurTempB : &blurTempA;
	}

	// Step 3: Combine scene + bloom and draw to window
	combine.setUniform("scene", sceneTexture.getTexture());
	combine.setUniform("bloom", src->getTexture());
	combine.setUniform("bloomIntensity", intensity);

	// Draw to window in default view (pixel coordinates)
	sf::View origView = window.getView();
	window.setView(window.getDefaultView());

	sf::Sprite finalSprite(sceneTexture.getTexture());
	window.draw(finalSprite, &combine);

	window.setView(origView);
}
