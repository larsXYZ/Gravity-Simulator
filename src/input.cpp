#include "input.h"

namespace
{
	// Focused by default, for programs without an event loop of their own.
	bool focused = true;
	bool focus_click = false;
	bool mouse_held = false;

	bool anyButtonPressed()
	{
		return sf::Mouse::isButtonPressed(sf::Mouse::Left)
			|| sf::Mouse::isButtonPressed(sf::Mouse::Right)
			|| sf::Mouse::isButtonPressed(sf::Mouse::Middle);
	}
}

bool input::update(const sf::Window& window)
{
	const bool was_focused = focused;
	focused = window.hasFocus();
	if (focused && !was_focused)
		focus_click = true;

	const bool drag_interrupted = !focused && mouse_held;
	if (!focused)
		mouse_held = false;
	return drag_interrupted;
}

void input::handleEvent(const sf::Event& event)
{
	if (event.type == sf::Event::GainedFocus)
		focus_click = true;
}

void input::endEvents()
{
	// Cleared after the events, so the release of a focusing click is still ignored.
	if (focus_click && !anyButtonPressed())
		focus_click = false;
	mouse_held = isMouseDown(sf::Mouse::Left) || isMouseDown(sf::Mouse::Right);
}

bool input::isFocused()
{
	return focused;
}

bool input::isFocusClick()
{
	return focus_click;
}

bool input::isMouseDown(sf::Mouse::Button button)
{
	return focused && !focus_click && sf::Mouse::isButtonPressed(button);
}

bool input::isKeyDown(sf::Keyboard::Key key)
{
	return focused && sf::Keyboard::isKeyPressed(key);
}
