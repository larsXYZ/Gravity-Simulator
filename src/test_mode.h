#pragma once

#include <SFML/Window/WindowHandle.hpp>
#include <string>

// Test mode (--test) lets scripts run the real game without disturbing the user:
// the window is never shown and never takes focus, settings and saves live in a
// temporary folder, the simulation starts paused, and errors never open a dialog.
namespace testmode
{
	void enable();
	bool isEnabled();

	// A window that exists for drawing only. Pass it to sf::RenderWindow::create.
	sf::WindowHandle createHiddenWindow(int width, int height);
	// SFML does not fetch messages for a window it did not create itself.
	void pumpMessages();

	// An invisible game must not be left behind. It closes when the process that
	// started it (--owner PID) has ended, or after this long without a command.
	void setOwner(unsigned long processId);
	void setIdleTimeout(int seconds);
	bool isAbandoned(double secondsSinceCommand);

	// Draw as on a PC without shaders (--no-shaders, only in test mode).
	void disableShaders();
	bool shadersDisabled();

	// Worlds without their clouds, to look at what lies under them (SET clouds 0, only in test mode).
	void showClouds(bool show);
	bool cloudsHidden();

	// File that receives the UDP port, for a port chosen by the system.
	void setPortFile(const std::string& path);
	void writePort(unsigned short port);

	// Removes the temporary settings folder.
	void cleanup();
}
