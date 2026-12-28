#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

// A simulation in the scenario menu: any save file in one of two folders.
//   resources/scenarios/                        comes with the game
//   %APPDATA%/Gravity-Simulator/scenarios/      the player's own
// An optional "scenario" block at the start of the file describes it:
//   "scenario": {"title": "Flower", "description": "...", "order": 3, "timestep": 20, "layers": "life trails", "enlarge": 2, "names": 1, "select": "Earth"}
// What is left out comes from the file name and the saved settings.
struct Scenario
{
	std::filesystem::path path;
	std::string title;
	std::string description;
	bool builtIn{ true };
	double order{ 1e9 };				// in the menu, then by title
	std::optional<float> timestep;
	std::optional<std::string> layers;	// the visualization layers to show; others are hidden
	float enlarge{ 0.0f };				// radius in pixels that a body has at least, or 0; larger bodies get more
	bool names{ false };				// show the names of the bodies

	std::string select;					// name or id of a body to show in Object Info

	std::string file() const;			// without folder and .json
};

// Built-in ones first. Files that are no save files are left out, with a warning the first time.
std::vector<Scenario> readScenarios();
std::filesystem::path playerScenarioFolder();
// By title or file name, in upper or lower case. Null when there is none.
const Scenario* findScenario(const std::vector<Scenario>& scenarios, const std::string& name);
std::string scenarioListJson(const std::vector<Scenario>& scenarios);
