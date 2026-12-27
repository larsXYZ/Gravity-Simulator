#pragma once

#include <SFML/Window.hpp>

// Mouse button and key state for the game window.
//
// sf::Mouse::isButtonPressed / sf::Keyboard::isKeyPressed report the state of
// the whole desktop, also when another program is in front. Always ask here
// instead: everything reads as released while the game is not focused, and the
// click that brings the window back into focus is not used as a tool click.
namespace input
{
	// Call once per frame before input is used. Returns true when focus was lost
	// with a mouse button held, so an unfinished drag should be cancelled.
	bool update(const sf::Window& window);
	void handleEvent(const sf::Event& event);
	void endEvents();

	bool isFocused();
	// True while the click that focused the window is still held.
	bool isFocusClick();

	bool isMouseDown(sf::Mouse::Button button);
	bool isKeyDown(sf::Keyboard::Key key);
}
