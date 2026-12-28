#pragma once

#include <optional>
#include <string>
#include <vector>

#include "SFML/Graphics.hpp"
#include "SFML/Window/Keyboard.hpp"

#include <TGUI/TGUI.hpp>
#include <TGUI/Backend/SFML-Graphics.hpp>

#include "sim_objects/celestial_body.h"

enum class FunctionType
{
	NEW_OBJECT,
	OBJECT_IN_ORBIT,
	ADVANCED_OBJECT_IN_ORBIT,
	REMOVE_OBJECT,
	EXPLODE_OBJECT,
	RESET_SIMULATION,
	SPAWN_SHIP,
	SHOW_INFO,
	ADD_RINGS,
	PROTO_SYSTEM,
	GENERATE_SYSTEM,
	FOLLOW_OBJECT,
	ADD_BOUND,
	NO_FUNCTION
};

struct Function
{
	sf::Keyboard::Key hotkey;
	std::string label;
	FunctionType type;
};

const std::vector<Function> function_info
{
	{sf::Keyboard::N, "New Object (N)", FunctionType::NEW_OBJECT},
	{sf::Keyboard::O, "New Object in orbit (O)", FunctionType::OBJECT_IN_ORBIT},
	{sf::Keyboard::A, "Adv Object in orbit (A)", FunctionType::ADVANCED_OBJECT_IN_ORBIT},
	{sf::Keyboard::D, "Remove object (D)", FunctionType::REMOVE_OBJECT},
	{sf::Keyboard::C, "Explode object (C)", FunctionType::EXPLODE_OBJECT},
	{sf::Keyboard::G, "Proto-system (G)", FunctionType::PROTO_SYSTEM},
	{sf::Keyboard::H, "Generate system (H)", FunctionType::GENERATE_SYSTEM},
	{sf::Keyboard::S, "Spawn ship (S)", FunctionType::SPAWN_SHIP},
	{sf::Keyboard::Q, "Rings (Q)", FunctionType::ADD_RINGS},
	{sf::Keyboard::I, "Info (I)", FunctionType::SHOW_INFO},
	{sf::Keyboard::F, "Follow object (F)", FunctionType::FOLLOW_OBJECT},
	{sf::Keyboard::B, "Bound (B)", FunctionType::ADD_BOUND}
};

FunctionType getSelectedFunction(tgui::ListBox::Ptr listbox);

void fillFunctionGUIDropdown(tgui::ListBox::Ptr listbox);

void setFunctionGUIFromHotkeys(tgui::ListBox::Ptr listbox, const sf::Event& event);

class Space;
class SpaceShip;
class Bound;

struct FunctionContext
{
	const FunctionType type;
	Space & space;
	SpaceShip & spaceship;
	sf::View & view;
	sf::RenderWindow & window;
	sf::Vector2i mouse_pos_window;
	sf::Vector2f mouse_pos_world;
	const bool is_mouse_on_widgets;
	tgui::Slider::Ptr mass_slider;
	tgui::ComboBox::Ptr object_type_selector;
	tgui::TextArea::Ptr new_object_info;
	Bound& bound;
	float zoom;
};

enum class PredictionEndReason { MaxSteps, Collision, Disintegration };

struct PredictionResult {
	std::vector<sf::Vertex> path;
	PredictionEndReason reason{ PredictionEndReason::MaxSteps };
	sf::Vector2f endPoint;
	sf::Vector2f endVelocity;
	struct CollisionMarker {
		sf::Vector2f position;
		float size;
	};
	std::vector<CollisionMarker> collisionMarkers;
	std::vector<CollisionMarker> simulatedMarkers;
};

PredictionResult predict_trajectory(const std::vector<class CelestialBody>& planets_orig, const class CelestialBody& subject, int steps = 200, int maxBodies = 30, double massRatio = 0.05, double corridorFactor = 3.0);

void executeFunction(FunctionContext& context);

// A body that is about to be added, and the one it is compared with.
struct Placement
{
	Planet body;
	int other_id;
	bool is_pair{ false }; // either may tear the other, else only the new one is torn
};
// Of the chosen tool; nothing when it does not add a body or there is no other body.
std::optional<Placement> currentPlacement(const FunctionContext& context);
// Drops an unfinished drag without applying it.
void cancelFunction();
void giveFunctionEvent(FunctionContext& context, sf::Event event);