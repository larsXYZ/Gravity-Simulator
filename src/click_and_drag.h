#pragma once

#include <SFML/Graphics.hpp>
#include <cmath>

class ClickAndDragHandler
{
	float zoom{1.f};
	bool is_dragging{false};
	sf::Vector2f last_mouse_pos_window{};
public:
	void update(sf::View & view,
				sf::RenderWindow& window,
				const sf::Event& new_event,
				bool zoom_towards_mouse = true)
	{
		switch (new_event.type)
		{
		case sf::Event::MouseMoved:
			{
				if (!is_dragging)
					break;

				sf::Vector2f mouse_position_now_window {static_cast<float>(new_event.mouseMove.x),
														static_cast<float>(new_event.mouseMove.y)};

				view.move(zoom*(last_mouse_pos_window - mouse_position_now_window));
				last_mouse_pos_window = mouse_position_now_window;

				break;
			}
		case sf::Event::MouseButtonReleased:
			{
				if (!is_dragging)
					break;

				if (new_event.mouseButton.button != sf::Mouse::Button::Right)
					break;

				is_dragging = false;
				break;
			}
		case sf::Event::MouseButtonPressed:
			{
				if (is_dragging)
					break;

				if (new_event.mouseButton.button != sf::Mouse::Button::Right)
					break;

				is_dragging = true;
				last_mouse_pos_window = sf::Vector2f( (float)new_event.mouseButton.x, 
													(float)new_event.mouseButton.y );
				break;
			}
		case sf::Event::MouseWheelScrolled:
			{
				if (new_event.mouseWheelScroll.delta == 0)
					break;

				float delta_zoom_factor = (new_event.mouseWheelScroll.delta > 0) ? (1.f / 1.15f) : 1.15f;

				if (zoom_towards_mouse)
				{
					sf::Vector2i mouse_pos{ new_event.mouseWheelScroll.x, new_event.mouseWheelScroll.y };
					sf::Vector2f before_zoom = window.mapPixelToCoords(mouse_pos, view);

					view.zoom(delta_zoom_factor);
					zoom *= delta_zoom_factor;

					sf::Vector2f after_zoom = window.mapPixelToCoords(mouse_pos, view);
					view.move(before_zoom - after_zoom);
				}
				else
				{
					view.zoom(delta_zoom_factor);
					zoom *= delta_zoom_factor;
				}
				break;
			}
		}
	}

	// How far a MouseMoved event is from where the view is held, in pixels; 0 for other events or without a drag.
	float drag_distance(const sf::Event& event) const
	{
		if (!is_dragging || event.type != sf::Event::MouseMoved)
			return 0.f;
		const float x = static_cast<float>(event.mouseMove.x) - last_mouse_pos_window.x;
		const float y = static_cast<float>(event.mouseMove.y) - last_mouse_pos_window.y;
		return std::sqrt(x * x + y * y);
	}

	void reset()
	{
		zoom = 1.f;
		is_dragging = false;
		last_mouse_pos_window = {};
	}

	void set_zoom(float new_zoom)
	{
		zoom = new_zoom;
	}

	float get_zoom() const
	{
		return zoom;
	}
};
