#pragma once

#include <SFML/Graphics.hpp>

// One unit per pixel, at the size the target has now. sf::RenderTarget::getDefaultView() keeps its first size.
inline sf::View pixelView(const sf::RenderTarget& target)
{
	return sf::View(sf::FloatRect(sf::Vector2f(), sf::Vector2f(target.getSize())));
}
