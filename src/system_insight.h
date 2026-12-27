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
// the simulation. Selecting a row highlights the body in the world (with an
// off-screen edge pointer when it leaves the view); double-click or Focus pans
// the view to it, and Info opens the existing Object Info panel.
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
		Parent,
		Distance,
		Life,
		Id
	};

	SystemInsight();

	// Builds the TGUI widgets and adds the panel to the GUI (starts hidden).
	void setup(Space& space, tgui::Gui& gui);

	// Shows/hides the panel (called from Space::syncConfigToWidgets).
	void set_open(bool open);
	bool is_open() const;

	// Opens/closes the panel by flipping Space::config.system_insight.
	void toggle(Space& space);

	int get_selected_id() const { return selected_id; }

	// True while the search box has keyboard focus (so hotkeys don't fire while typing).
	bool is_focused() const;

	// Per-frame hook: handles deferred Focus/Info actions, syncs the panel with
	// config.system_insight and refreshes the table on a throttled cadence.
	void update(Space& space, sf::View& view, const sf::RenderWindow& window);

	// Per-frame hook: draws the world-space highlight and the screen-space
	// name label / off-screen pointer for the selected body.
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
		int parentId{ -1 };
		BodyType bodyType{ ROCKY };
		int lifeLevel{ 0 };
		bool hasParent{ false };
		bool isMoon{ false };
		bool habitable{ false };

		double mass{ 0.0 };
		double radius{ 0.0 };
		double tempK{ 0.0 };
		double speed{ 0.0 };
		double parentDist{ 0.0 };

		std::string name;
		std::string nameLower;
		std::string type;
		std::string typeLower;
		std::string parentName;
		std::string parentLower;
		std::string searchText;

		std::vector<tgui::String> cells;
	};

	Space* m_space{ nullptr };
	bool m_fontLoaded{ false };
	sf::Font m_font;

	tgui::ChildWindow::Ptr panel;
	tgui::EditBox::Ptr searchBox;
	tgui::ComboBox::Ptr typeFilter;
	tgui::ComboBox::Ptr lifeFilter;
	tgui::CheckBox::Ptr moonsOnlyBox;
	tgui::CheckBox::Ptr habitableBox;
	tgui::Label::Ptr sortLabel;
	tgui::ComboBox::Ptr sortBox;
	tgui::Button::Ptr orderButton;
	tgui::Label::Ptr countLabel;
	tgui::Button::Ptr focusButton;
	tgui::Button::Ptr infoButton;
	tgui::ListView::Ptr listView;

	SortKey sortKey{ SortKey::Name };
	bool ascending{ true };
	bool syncingControls{ false };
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

	sf::Clock pulseClock;
	sf::Clock refreshClock;

	void refresh(Space& space);
	void rebuildList(bool revealSelection);
	void updateHeaders();
	void syncSortControls();
	void onHeaderClicked(int column);
	void onSortBoxSelected(int index);
	void toggleOrder();

	SortKey sortKeyForColumn(int column) const;
	int columnForSortKey(SortKey key) const;
};
