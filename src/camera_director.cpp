#include "camera_director.h"

#include <algorithm>
#include <cmath>

#include "space.h"

namespace
{
	// A long frame (loading, STEP) pauses the move instead of making it jump.
	constexpr double MAX_FRAME_SECONDS = 0.1;

	double applyEase(CameraEase ease, double t)
	{
		switch (ease)
		{
		case CameraEase::LINEAR: return t;
		case CameraEase::IN:     return t * t * t;
		case CameraEase::OUT:    { const double u = 1.0 - t; return 1.0 - u * u * u; }
		default:                 return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
		}
	}

	sf::Vector2f anchorOffset(sf::Vector2f anchor, sf::Vector2f size)
	{
		return { (anchor.x - 0.5f) * size.x, (anchor.y - 0.5f) * size.y };
	}
}

void CameraDirector::Track::start(double seconds, CameraEase e)
{
	active = true;
	elapsed = 0.0;
	duration = seconds;
	ease = e;
}

double CameraDirector::Track::advance(double dt)
{
	elapsed += dt;
	if (elapsed >= duration)
	{
		active = false;
		return 1.0;
	}
	return applyEase(ease, elapsed / duration);
}

void CameraDirector::begin(Space& space, const sf::View& view)
{
	if (!engaged || view.getCenter() != expected_center || view.getSize() != expected_size)
	{
		pan.active = zoom.active = false;
		target = {};
		clock.restart();
	}
	space.object_tracker.deactivate();
	engaged = true;
	active_anchor = anchor;
	expected_center = view.getCenter();
	expected_size = view.getSize();
	focus = expected_center + anchorOffset(active_anchor, expected_size);
	if (!zoom.active)
		width = expected_size.x;
}

// Current position; a target that no longer exists stays where it was last seen.
sf::Vector2f CameraDirector::locate(Space& space, Target& t)
{
	if (t.kind == Target::BODY)
	{
		if (const Planet* body = space.findPlanetPtr(t.id))
			t.point = { static_cast<float>(body->getx()), static_cast<float>(body->gety()) };
		else
			t.kind = Target::POINT;
	}
	else if (t.kind == Target::SHIP)
	{
		if (space.ship.isExist())
			t.point = space.ship.getpos();
		else
			t.kind = Target::POINT;
	}
	return t.point;
}

void CameraDirector::startZoom(Space& space, const sf::View& view, double new_width, double seconds, CameraEase ease)
{
	zoom_from = view.getSize().x;
	zoom_log_ratio = std::log(new_width / zoom_from);
	handler_zoom_from = space.click_and_drag_handler.get_zoom();
	zoom.start(seconds, ease);
}

void CameraDirector::moveTo(Space& space, const sf::View& view, const Target& new_target,
	std::optional<double> new_width, double seconds, CameraEase ease)
{
	begin(space, view);
	source_offset = focus - locate(space, target);
	source = target;
	target = new_target;
	pan_log_ratio = 0.0;
	pan.start(seconds, ease);
	if (new_width)
	{
		startZoom(space, view, *new_width, seconds, ease);
		pan_log_ratio = zoom_log_ratio;
	}
}

void CameraDirector::zoomTo(Space& space, const sf::View& view, double new_width, double seconds, CameraEase ease)
{
	// A body tracked with the Follow tool stays tracked during the zoom.
	if (space.object_tracker.is_active())
	{
		Target tracked;
		tracked.kind = space.object_tracker.is_tracking_spaceship() ? Target::SHIP : Target::BODY;
		tracked.id = space.object_tracker.get_target_id();
		moveTo(space, view, tracked, new_width, seconds, ease);
		return;
	}

	const sf::Vector2f previous_anchor = active_anchor;
	begin(space, view);
	if (target.kind == Target::POINT && !pan.active)
	{
		target.point = focus;
	}
	else if (previous_anchor != active_anchor)
	{
		// The subject has to glide to its new place on screen.
		moveTo(space, view, Target(target), new_width, seconds, ease);
		return;
	}
	startZoom(space, view, new_width, seconds, ease);
}

void CameraDirector::stop()
{
	engaged = pan.active = zoom.active = false;
	target = {};
}

void CameraDirector::reset()
{
	stop();
	anchor = active_anchor = { 0.5f, 0.5f };
}

std::string CameraDirector::status() const
{
	if (!engaged) return "idle";
	return (pan.active || zoom.active) ? "moving" : "following";
}

void CameraDirector::update(Space& space, sf::View& view)
{
	if (!engaged) return;
	if (view.getCenter() != expected_center || view.getSize() != expected_size)
	{
		stop();
		return;
	}

	const double dt = std::min(static_cast<double>(clock.restart().asSeconds()), MAX_FRAME_SECONDS);

	if (zoom.active)
	{
		const double progress = zoom.advance(dt);
		// Geometric interpolation: every moment magnifies by the same factor.
		const double factor = std::exp(zoom_log_ratio * progress);
		width = zoom_from * factor;
		// Line widths and mouse dragging scale along, like with the mouse wheel.
		space.click_and_drag_handler.set_zoom(static_cast<float>(handler_zoom_from * factor));
	}

	const sf::Vector2f to = locate(space, target);

	double pan_progress = 1.0;
	if (pan.active)
	{
		pan_progress = pan.advance(dt);
		// Together with a zoom, pan in step with the width. This is a zoom about
		// one fixed point, so the subject does not swing across the screen.
		if (std::abs(pan_log_ratio) > 1e-6)
			pan_progress = std::expm1(pan_log_ratio * pan_progress) / std::expm1(pan_log_ratio);
	}
	// Exactly on target once arrived, so rounding cannot make a followed body shimmer.
	if (pan_progress >= 1.0)
	{
		focus = to;
	}
	else
	{
		const sf::Vector2f from = locate(space, source) + source_offset;
		focus = from + (to - from) * static_cast<float>(pan_progress);
	}

	const sf::Vector2f old_size = view.getSize();
	const sf::Vector2f size(static_cast<float>(width), static_cast<float>(width * old_size.y / old_size.x));
	view.setSize(size);
	view.setCenter(focus - anchorOffset(active_anchor, size));
	expected_center = view.getCenter();
	expected_size = view.getSize();

	if (target.kind == Target::POINT && !pan.active && !zoom.active)
		stop();
}
