#pragma once

#include <optional>
#include <string>
#include <SFML/Graphics.hpp>

class Space;

enum class CameraEase { SMOOTH, LINEAR, IN, OUT };

// Smooth, scripted camera moves (UDP CAM command). Moves run on real time, so
// they are independent of the simulation timestep and also work while paused.
//
// The camera is described by a focus (the world point shown at the anchor, a
// fraction of the screen) and a width in world units. Focus and width have
// separate tracks, so a zoom can be started during a pan or while following.
// Anything else that changes the view (mouse, RESET, LOAD, object tracking)
// takes over and cancels the move.
class CameraDirector
{
public:
	struct Target
	{
		enum Kind { POINT, BODY, SHIP } kind{ POINT };
		sf::Vector2f point{};
		int id{ -1 };
	};

	void moveTo(Space& space, const sf::View& view, const Target& target,
		std::optional<double> width, double seconds, CameraEase ease);
	void zoomTo(Space& space, const sf::View& view, double width, double seconds, CameraEase ease);
	void setAnchor(sf::Vector2f new_anchor) { anchor = new_anchor; }
	void stop();
	void reset();
	void update(Space& space, sf::View& view);

	// "moving", "following" or "idle"
	std::string status() const;

private:
	struct Track
	{
		bool active{ false };
		double elapsed{ 0.0 };
		double duration{ 0.0 };
		CameraEase ease{ CameraEase::SMOOTH };

		void start(double seconds, CameraEase e);
		double advance(double dt);	// Returns eased progress 0..1, clears active at the end
	};

	void begin(Space& space, const sf::View& view);
	static sf::Vector2f locate(Space& space, Target& t);
	void startZoom(Space& space, const sf::View& view, double width, double seconds, CameraEase ease);

	bool engaged{ false };
	sf::Vector2f anchor{ 0.5f, 0.5f };
	sf::Vector2f active_anchor{ 0.5f, 0.5f };
	sf::Clock clock;

	Track pan;
	Target target;
	sf::Vector2f focus{};
	// Where the pan came from. Still tracks a body that was being followed, so
	// leaving it starts with its motion instead of an abrupt stop.
	Target source;
	sf::Vector2f source_offset{};
	double pan_log_ratio{ 0.0 };	// ln(width ratio) when the pan shares its timing with a zoom

	Track zoom;
	double width{ 0.0 };
	double zoom_from{ 0.0 };
	double zoom_log_ratio{ 0.0 };
	float handler_zoom_from{ 1.f };

	// Last view written, used to detect that something else moved the camera.
	sf::Vector2f expected_center{};
	sf::Vector2f expected_size{};
};
