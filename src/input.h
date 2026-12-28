#pragma once

#include <SFML/Window.hpp>
#include <string>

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
	// Relative to the window.
	sf::Vector2i mousePosition(const sf::Window& window);

	// The next event of the window, then those of the virtual mouse and keyboard.
	bool pollEvent(sf::Window& window, sf::Event& event);

	// A virtual mouse and keyboard replace the real ones, for scripts driving a
	// hidden game (--test). Queued actions are done one per drawn frame, because
	// tools look at the held buttons once per frame, like with a real click.
	void useVirtual();
	void queueMouseMove(sf::Vector2i position);
	void queueMouseButton(sf::Mouse::Button button, bool down);
	void queueMouseWheel(float delta);
	void queueKey(sf::Keyboard::Key key, bool down);
	void queueText(const sf::String& text);
	// True until every queued action has been seen by a fully drawn frame.
	bool isBusy();
	void frameDrawn();

	// Names as in UDP KEY; Unknown when there is no such key.
	sf::Keyboard::Key keyFromName(const std::string& name);
}
