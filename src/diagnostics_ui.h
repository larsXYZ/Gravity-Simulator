#pragma once

#include <cstdint>
#include <deque>

#include <SFML/Graphics.hpp>
#include <TGUI/TGUI.hpp>
#include <TGUI/Backend/SFML-Graphics.hpp>

#include "diagnostics.h"

class Space;

// In-game diagnostics overlay: top-center toast for warnings/errors, an unseen
// badge near the Options cog and a white "Diagnostics" log window.
// Lives on the existing tgui::Gui in Space::runSim.
class DiagnosticsUi
{
public:
	DiagnosticsUi(tgui::Gui& gui, sf::RenderWindow& window, Space& space);

	// Creates and attaches all widgets to the Gui (call after gui setup).
	void init();
	// Call once per frame before drawing (measures frame delta internally so
	// toast timers use real wall-clock frame time, not a partial-loop delta).
	void update(Space& space);
	// Minimal SFML-only alert strip used when the HUD is hidden (F1).
	void drawFallback(sf::RenderWindow& window);
	// Opens (and refreshes) the Diagnostics log window.
	void openWindow();

private:
	void startNextToast();
	void dismissCurrentToast();
	void refreshLog();
	void refreshBadge(const diag::Snapshot& snap);
	void layoutToast();

	tgui::Gui& gui_;
	sf::RenderWindow& window_;
	Space* space_{ nullptr };

	tgui::Panel::Ptr toastPanel_;
	tgui::Label::Ptr toastLabel_;
	tgui::Button::Ptr toastDismiss_;

	tgui::Button::Ptr badge_;

	tgui::ChildWindow::Ptr diagWindow_;
	tgui::TextArea::Ptr logText_;
	tgui::Label::Ptr pathLabel_;
	tgui::CheckBox::Ptr showConsoleCheckBox_;
	tgui::Button::Ptr openLogButton_;
	tgui::Button::Ptr copyButton_;
	tgui::Button::Ptr clearButton_;
	bool syncingConsole_{ false };

	sf::Font fallbackFont_;
	bool fallbackFontLoaded_{ false };
	sf::Clock frameClock_;

	std::deque<diag::Alert> pendingAlerts_;
	bool toastActive_{ false };
	diag::Alert currentAlert_;
	float toastTimer_{ 0.0f };
	uint64_t lastAlertRevision_{ 0 };
	uint64_t lastRevision_{ 0 };
	bool initialized_{ false };
};
