#include "input.h"

#include <deque>
#include <map>
#include <set>
#include <vector>

namespace
{
	// Focused by default, for programs without an event loop of their own.
	bool focused = true;
	bool focus_click = false;
	bool mouse_held = false;

	bool is_virtual = false;
	sf::Vector2i virtual_mouse{ -1, -1 }; // outside the window until the first move
	std::set<sf::Mouse::Button> virtual_buttons;
	std::set<sf::Keyboard::Key> virtual_keys;
	std::set<sf::Keyboard::Key> held_keys; // as of the event being handled
	bool repeat = false; // the event being handled
	std::deque<std::vector<sf::Event>> actions;
	std::deque<sf::Event> virtual_events; // of the action being done in this frame
	bool action_undrawn = false;

	// What a key types; 0 for nothing.
	sf::Uint32 letterOf(const sf::Event::KeyEvent& key)
	{
		if (key.code >= sf::Keyboard::A && key.code <= sf::Keyboard::Z)
			return (key.shift ? 'A' : 'a') + (key.code - sf::Keyboard::A);
		return key.code == sf::Keyboard::Comma ? ',' : key.code == sf::Keyboard::Period ? '.' : key.code == sf::Keyboard::Space ? ' ' : 0;
	}

	void startNextAction()
	{
		if (actions.empty())
			return;
		for (sf::Event event : actions.front())
		{
			switch (event.type)
			{
			case sf::Event::MouseMoved:
				virtual_mouse = { event.mouseMove.x, event.mouseMove.y };
				break;
			case sf::Event::MouseButtonPressed:
			case sf::Event::MouseButtonReleased:
				if (event.type == sf::Event::MouseButtonPressed)
					virtual_buttons.insert(event.mouseButton.button);
				else
					virtual_buttons.erase(event.mouseButton.button);
				event.mouseButton.x = virtual_mouse.x;
				event.mouseButton.y = virtual_mouse.y;
				break;
			case sf::Event::MouseWheelScrolled:
				event.mouseWheelScroll.x = virtual_mouse.x;
				event.mouseWheelScroll.y = virtual_mouse.y;
				break;
			case sf::Event::KeyPressed:
			case sf::Event::KeyReleased:
				if (event.type == sf::Event::KeyPressed)
					virtual_keys.insert(event.key.code);
				else
					virtual_keys.erase(event.key.code);
				event.key.control = virtual_keys.count(sf::Keyboard::LControl) || virtual_keys.count(sf::Keyboard::RControl);
				event.key.shift = virtual_keys.count(sf::Keyboard::LShift) || virtual_keys.count(sf::Keyboard::RShift);
				break;
			default:
				break;
			}
			virtual_events.push_back(event);
			if (event.type == sf::Event::KeyPressed && !event.key.control)
				if (const sf::Uint32 letter = letterOf(event.key))
				{
					sf::Event text{}; // follows from Windows as well
					text.type = sf::Event::TextEntered;
					text.text.unicode = letter;
					virtual_events.push_back(text);
				}
		}
		actions.pop_front();
		action_undrawn = true;
	}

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
	startNextAction();
	focused = is_virtual || window.hasFocus();
	if (focused && !was_focused)
		focus_click = true;

	const bool drag_interrupted = !focused && mouse_held;
	if (!focused)
		mouse_held = false;
	return drag_interrupted;
}

void input::handleEvent(const sf::Event& event)
{
	repeat = event.type == sf::Event::KeyPressed && held_keys.count(event.key.code);
	if (event.type == sf::Event::GainedFocus)
		focus_click = true;
	else if (event.type == sf::Event::LostFocus)
		held_keys.clear(); // their release goes to another window
	else if (event.type == sf::Event::KeyPressed)
		held_keys.insert(event.key.code);
	else if (event.type == sf::Event::KeyReleased)
		held_keys.erase(event.key.code);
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
	if (is_virtual)
		return virtual_buttons.count(button) > 0;
	return focused && !focus_click && sf::Mouse::isButtonPressed(button);
}

bool input::isKeyDown(sf::Keyboard::Key key)
{
	if (is_virtual)
		return virtual_keys.count(key) > 0;
	return focused && sf::Keyboard::isKeyPressed(key);
}

bool input::wasKeyDown(sf::Keyboard::Key key)
{
	return held_keys.count(key) > 0;
}

bool input::isRepeat()
{
	return repeat;
}

sf::Vector2i input::mousePosition(const sf::Window& window)
{
	return is_virtual ? virtual_mouse : sf::Mouse::getPosition(window);
}

bool input::pollEvent(sf::Window& window, sf::Event& event)
{
	// Also a hidden window gets focus events, which made the next click a focus_click, and those of
	// the user's game controller.
	if (!is_virtual)
		return window.pollEvent(event);
	if (virtual_events.empty())
		return false;
	event = virtual_events.front();
	virtual_events.pop_front();
	return true;
}

void input::useVirtual()
{
	is_virtual = true;
}

void input::queueMouseMove(sf::Vector2i position)
{
	sf::Event event{};
	event.type = sf::Event::MouseMoved;
	event.mouseMove = { position.x, position.y };
	actions.push_back({ event });
}

void input::queueMouseButton(sf::Mouse::Button button, bool down)
{
	sf::Event event{};
	event.type = down ? sf::Event::MouseButtonPressed : sf::Event::MouseButtonReleased;
	event.mouseButton.button = button;
	actions.push_back({ event });
}

void input::queueMouseWheel(float delta)
{
	sf::Event event{};
	event.type = sf::Event::MouseWheelScrolled;
	event.mouseWheelScroll.wheel = sf::Mouse::VerticalWheel;
	event.mouseWheelScroll.delta = delta;
	actions.push_back({ event });
}

namespace
{
	sf::Event keyEvent(sf::Keyboard::Key key, bool down)
	{
		sf::Event event{};
		event.type = down ? sf::Event::KeyPressed : sf::Event::KeyReleased;
		event.key.code = key;
		return event;
	}
}

void input::queueKey(sf::Keyboard::Key key, bool down)
{
	actions.push_back({ keyEvent(key, down) });
}

void input::queueKeyTap(sf::Keyboard::Key key)
{
	actions.push_back({ keyEvent(key, true), keyEvent(key, false) });
}

void input::queueText(const sf::String& text)
{
	std::vector<sf::Event> letters;
	for (const sf::Uint32 letter : text)
	{
		sf::Event event{};
		event.type = sf::Event::TextEntered;
		event.text.unicode = letter;
		letters.push_back(event);
	}
	actions.push_back(std::move(letters));
}

void input::queueResize(sf::Vector2u size)
{
	sf::Event event{};
	event.type = sf::Event::Resized;
	event.size = { size.x, size.y };
	actions.push_back({ event });
}

bool input::isBusy()
{
	return !actions.empty() || action_undrawn;
}

void input::frameDrawn()
{
	action_undrawn = false;
}

sf::Keyboard::Key input::keyFromName(const std::string& name)
{
	if (name.size() == 1 && name[0] >= 'A' && name[0] <= 'Z')
		return static_cast<sf::Keyboard::Key>(sf::Keyboard::A + (name[0] - 'A'));

	static const std::map<std::string, sf::Keyboard::Key> keys{
		{ "COMMA", sf::Keyboard::Comma }, { "PERIOD", sf::Keyboard::Period },
		{ "UP", sf::Keyboard::Up }, { "DOWN", sf::Keyboard::Down },
		{ "LEFT", sf::Keyboard::Left }, { "RIGHT", sf::Keyboard::Right },
		{ "SPACE", sf::Keyboard::Space }, { "ENTER", sf::Keyboard::Enter },
		{ "ESCAPE", sf::Keyboard::Escape }, { "BACKSPACE", sf::Keyboard::Backspace },
		{ "LCTRL", sf::Keyboard::LControl }, { "RCTRL", sf::Keyboard::RControl },
		{ "LSHIFT", sf::Keyboard::LShift }, { "RSHIFT", sf::Keyboard::RShift },
		{ "F1", sf::Keyboard::F1 }, { "F2", sf::Keyboard::F2 }, { "F3", sf::Keyboard::F3 },
		{ "F4", sf::Keyboard::F4 }, { "F5", sf::Keyboard::F5 }, { "F6", sf::Keyboard::F6 },
		{ "F7", sf::Keyboard::F7 }, { "F8", sf::Keyboard::F8 }, { "F9", sf::Keyboard::F9 },
		{ "F10", sf::Keyboard::F10 }, { "F11", sf::Keyboard::F11 }, { "F12", sf::Keyboard::F12 },
	};
	const auto match = keys.find(name);
	return match == keys.end() ? sf::Keyboard::Unknown : match->second;
}
