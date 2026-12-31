#pragma once

#include <SFML/Graphics.hpp>
#include <TGUI/TGUI.hpp>
#include <TGUI/Backend/SFML-Graphics.hpp>

#include <string>
#include <vector>

#include "CONSTANTS.h"

class Space;
class CelestialBody;

// "System Insight" panel: a live, sortable, filterable table of every body in
// the simulation but gas clouds. Double-clicking a row pans the view to that body and opens
// the existing Object Info panel.
class SystemInsight
{
public:
	enum class SortKey
	{
		Name = 0,
		Type,
		Mass,
		Radius,
		Temperature,
		Speed,
		Life,
		Id
	};

	SystemInsight();

	// Name, Type, Mass, Radius, Temp, Speed, Life. Type holds the longest type name ("Supermassive black
	// hole"), Life the longest "Interplan. <civ name>".
	static constexpr int kColumnCount = 7;
	static constexpr float kColumnWidths[kColumnCount] = { 100.0f, 132.0f, 48.0f, 44.0f, 52.0f, 48.0f, 132.0f };

	// Builds the TGUI widgets and adds the panel to the GUI (starts hidden).
	void setup(Space& space, tgui::Gui& gui);

	// Shows/hides the panel (called from Space::syncConfigToWidgets).
	void set_open(bool open);
	bool is_open() const;

	// Opens/closes the panel by flipping Space::config.system_insight.
	void toggle(Space& space);

	int get_selected_id() const { return selected_id; }

	// What a double click on a row does: the camera jumps to the body and Object Info opens, in the next
	// update(). Nothing when the body is gone. Also for the event ticker; works with the panel closed.
	void go_to(int id);

	// Clears the selected row/connector line (used when the scene is cleared).
	void clear_selection();

	// True while the search box has keyboard focus (so hotkeys don't fire while typing).
	bool is_focused() const;

	// Per-frame hook: handles deferred Focus/Info actions, syncs the panel with
	// config.system_insight and refreshes the table on a throttled cadence.
	void update(Space& space, sf::View& view, const sf::RenderWindow& window);

	// Draws a thin connector line from the panel's nearest corner to the
	// currently selected body. Called before gui.draw() so the panel stays above it.
	void render(Space& space, sf::RenderWindow& window, const sf::View& worldView);

private:
	enum class LifeFilter
	{
		Any = 0,
		Lifeless,
		Living,
		Civilization
	};

	struct Row
	{
		int id{ -1 };
		BodyType bodyType{ ROCKY };
		int lifeLevel{ 0 };

		double mass{ 0.0 };
		double radius{ 0.0 };
		double tempK{ 0.0 };
		double speed{ 0.0 };

		std::string name;
		std::string nameLower;
		std::string type;
		std::string typeLower;
		std::string searchText;

		std::vector<tgui::String> cells;
	};

	Space* m_space{ nullptr };

	tgui::ChildWindow::Ptr panel;
	tgui::EditBox::Ptr searchBox;
	tgui::ComboBox::Ptr typeFilter;
	tgui::ComboBox::Ptr lifeFilter;
	tgui::Label::Ptr countLabel;
	tgui::ListView::Ptr listView;

	SortKey sortKey{ SortKey::Mass };
	bool ascending{ false };
	bool rebuilding{ false };
	bool dirty{ true };
	bool resetViewOnNextRefresh{ false };
	size_t lastPlanetCount{ 0 };
	int lastEpoch{ -1 };

	int selected_id{ -1 };
	int pendingFocusId{ -1 };
	int pendingInfoId{ -1 };

	std::vector<int> visibleIds;
	std::vector<std::vector<tgui::String>> displayedCells;
	std::vector<std::vector<tgui::String>> targetCells;
	bool cellSyncPending{ false };
	size_t cellSyncRow{ 0 };
	size_t cellSyncCol{ 0 };

	sf::Clock refreshClock;

	void refresh(Space& space);
	void processPendingCellPatches();
	void rebuildList(bool revealSelection);
	void updateHeaders();
	void onHeaderClicked(int column);

	SortKey sortKeyForColumn(int column) const;
	int columnForSortKey(SortKey key) const;
};
