#pragma once

#include <sstream>
#include <string>
#include <TGUI/TGUI.hpp>
#include <TGUI/Backend/SFML-Graphics.hpp>

// UDP commands that use the interface like a person would, for test games.
// They queue virtual mouse and key actions (input.h); the answer is sent once
// those are done.
namespace uicontrol
{
	// MOUSE, KEYDOWN and KEYUP.
	std::string inputCommand(const std::string& command, std::istringstream& args);
	// UI LIST, GET, SET, CLICK and CLOSE. Only what is visible can be used.
	std::string uiCommand(std::istringstream& args, tgui::Gui& gui, bool guiShown);
}
