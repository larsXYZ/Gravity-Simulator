#include "system_insight.h"

#include "space.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <unordered_map>

namespace
{
	constexpr float kRefreshIntervalSeconds = 0.2f; // ~5 Hz, independent of frame rate
	constexpr int kColumnCount = 9;
	constexpr const char* kBaseHeaders[kColumnCount] = {
		"Name", "Type", "Mass", "Radius", "Temp", "Speed", "Parent", "Dist", "Life"
	};
	constexpr float kColumnWidths[kColumnCount] = {
		100.0f, 80.0f, 48.0f, 44.0f, 52.0f, 48.0f, 60.0f, 50.0f, 128.0f
	};

	std::string toLowerAscii(std::string s)
	{
		for (char& c : s)
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		return s;
	}

	std::string fmtFixed(double v, int precision, const char* fallback = "-")
	{
		if (!std::isfinite(v))
			return fallback;
		std::ostringstream ss;
		ss << std::fixed << std::setprecision(precision) << v;
		return ss.str();
	}

	double finiteOr(double v, double fallback)
	{
		return std::isfinite(v) ? v : fallback;
	}

	std::string shortLifeLabel(lType type)
	{
		switch (type)
		{
		case NONE: return "-";
		case SINGLECELL: return "Unicellular";
		case MULTICELL_SIMPLE: return "Multicellular";
		case MULTICELL_COMPLEX: return "Complex";
		case INTELLIGENT_TRIBAL: return "Tribal";
		case INTELLIGENT_GLOBAL: return "Global";
		case INTELLIGENT_INTERPLANETARY: return "Interplan.";
		case COLONY: return "Colony";
		default: return "-";
		}
	}

	bool defaultAscendingFor(SystemInsight::SortKey key)
	{
		switch (key)
		{
		// "Biggest/hottest/fastest first" is the useful default for numeric columns.
		case SystemInsight::SortKey::Mass:
		case SystemInsight::SortKey::Radius:
		case SystemInsight::SortKey::Temperature:
		case SystemInsight::SortKey::Speed:
		case SystemInsight::SortKey::Life:
			return false;
		default:
			return true;
		}
	}

	int compareStrings(const std::string& a, const std::string& b)
	{
		const int cmp = a.compare(b);
		return cmp < 0 ? -1 : (cmp > 0 ? 1 : 0);
	}

	int compareDoubles(double a, double b)
	{
		return a < b ? -1 : (a > b ? 1 : 0);
	}

	// --- world-space / screen-space marker drawing helpers -------------------

	void addThickSegment(sf::VertexArray& quads, sf::Vector2f a, sf::Vector2f b, float thickness, sf::Color color)
	{
		const sf::Vector2f d = b - a;
		const float len = std::hypot(d.x, d.y);
		if (len <= 1e-6f)
			return;
		const sf::Vector2f n(-d.y / len * thickness * 0.5f, d.x / len * thickness * 0.5f);
		quads.append(sf::Vertex(a + n, color));
		quads.append(sf::Vertex(b + n, color));
		quads.append(sf::Vertex(b - n, color));
		quads.append(sf::Vertex(a - n, color));
	}

	struct TextBox
	{
		sf::Text text;
		sf::Vector2f size;
	};

	TextBox makeTextBox(const sf::Font& font, const std::string& str, unsigned int charSize)
	{
		TextBox tb;
		tb.text.setFont(font);
		tb.text.setString(str);
		tb.text.setCharacterSize(charSize);
		tb.text.setFillColor(sf::Color(255, 255, 255, 245));
		const sf::FloatRect b = tb.text.getLocalBounds();
		tb.size = { b.left + b.width + 12.0f, std::max(b.top + b.height, static_cast<float>(charSize)) + 7.0f };
		return tb;
	}

	void drawTextBox(sf::RenderWindow& window, TextBox& tb, sf::Vector2f topLeft, sf::Uint8 accentAlpha)
	{
		topLeft.x = std::round(topLeft.x);
		topLeft.y = std::round(topLeft.y);
		const sf::FloatRect b = tb.text.getLocalBounds();

		sf::RectangleShape back(tb.size);
		back.setPosition(topLeft);
		back.setFillColor(sf::Color(0, 0, 0, 165));
		window.draw(back);

		sf::RectangleShape accent({ 2.0f, tb.size.y });
		accent.setPosition(topLeft);
		accent.setFillColor(sf::Color(90, 235, 255, accentAlpha));
		window.draw(accent);

		tb.text.setPosition(std::round(topLeft.x + 7.0f - b.left), std::round(topLeft.y + 3.0f - b.top));
		window.draw(tb.text);
	}
}

SystemInsight::SystemInsight()
{
	m_fontLoaded = m_font.loadFromFile("sansation.ttf");
}

bool SystemInsight::is_open() const
{
	return panel && panel->isVisible();
}

bool SystemInsight::is_focused() const
{
	return panel && panel->isVisible() && searchBox && searchBox->isFocused();
}

void SystemInsight::set_open(bool open)
{
	if (!panel)
		return;

	if (open)
	{
		if (!panel->isVisible())
		{
			panel->setVisible(true);
			dirty = true;
		}
	}
	else
	{
		if (panel->isVisible())
			panel->setVisible(false);
		pendingFocusId = -1;
	}
}

void SystemInsight::toggle(Space& space)
{
	space.config.system_insight = !space.config.system_insight;
	space.syncConfigToWidgets();
}

void SystemInsight::setup(Space& space, tgui::Gui& gui)
{
	m_space = &space;

	panel = tgui::ChildWindow::create("System Insight");
	panel->setResizable(true);
	panel->setClientSize({ 640, 330 });
	panel->setMinimumSize({ 560, 250 });
	panel->setPosition("100% - 660", 70);
	panel->setVisible(false);
	panel->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);
	panel->onClose([this]() {
		if (m_space)
			m_space->config.system_insight = false;
		pendingFocusId = -1;
	});
	gui.add(panel);

	auto styleLabel = [](const tgui::Label::Ptr& lbl, const std::string& text, float x, float y, unsigned int size) {
		lbl->setText(text);
		lbl->setPosition(x, y);
		lbl->setTextSize(size);
		lbl->getRenderer()->setTextColor(sf::Color::Black);
	};

	// --- Row 1: search, type filter, life filter, quick checkboxes ----------
	searchBox = tgui::EditBox::create();
	searchBox->setPosition(10, 8);
	searchBox->setSize(168, 24);
	searchBox->setTextSize(12);
	searchBox->setDefaultText("Search name / civ...");
	searchBox->onTextChange([this](const tgui::String&) {
		resetViewOnNextRefresh = true;
		dirty = true;
	});
	panel->add(searchBox);

	typeFilter = tgui::ComboBox::create();
	typeFilter->setPosition(184, 8);
	typeFilter->setSize(126, 24);
	typeFilter->setTextSize(12);
	typeFilter->addItem("All types");
	for (int t = 0; t < 8; ++t)
		typeFilter->addItem(CelestialBody::getTypeString(static_cast<BodyType>(t)));
	typeFilter->setSelectedItemByIndex(0);
	typeFilter->onItemSelect([this](int) {
		resetViewOnNextRefresh = true;
		dirty = true;
	});
	panel->add(typeFilter);

	lifeFilter = tgui::ComboBox::create();
	lifeFilter->setPosition(316, 8);
	lifeFilter->setSize(126, 24);
	lifeFilter->setTextSize(12);
	lifeFilter->addItem("Any life");
	lifeFilter->addItem("Lifeless");
	lifeFilter->addItem("Living");
	lifeFilter->addItem("Civilization");
	lifeFilter->setSelectedItemByIndex(0);
	lifeFilter->onItemSelect([this](int) {
		resetViewOnNextRefresh = true;
		dirty = true;
	});
	panel->add(lifeFilter);

	moonsOnlyBox = tgui::CheckBox::create("Moons only");
	moonsOnlyBox->setPosition(450, 11);
	moonsOnlyBox->setTextSize(11);
	moonsOnlyBox->getRenderer()->setTextColor(sf::Color::Black);
	moonsOnlyBox->onChange([this](bool) {
		resetViewOnNextRefresh = true;
		dirty = true;
	});
	panel->add(moonsOnlyBox);

	habitableBox = tgui::CheckBox::create("Habitable");
	habitableBox->setPosition(534, 11);
	habitableBox->setTextSize(11);
	habitableBox->getRenderer()->setTextColor(sf::Color::Black);
	habitableBox->onChange([this](bool) {
		resetViewOnNextRefresh = true;
		dirty = true;
	});
	panel->add(habitableBox);

	// --- Row 2: sort controls, result count, actions -------------------------
	sortLabel = tgui::Label::create();
	styleLabel(sortLabel, "Sort:", 10, 41, 12);
	panel->add(sortLabel);

	sortBox = tgui::ComboBox::create();
	sortBox->setPosition(44, 37);
	sortBox->setSize(130, 24);
	sortBox->setTextSize(12);
	for (const char* name : { "Name", "Type", "Mass", "Radius", "Temperature", "Speed", "Parent", "Distance", "Life", "ID" })
		sortBox->addItem(name);
	sortBox->setSelectedItemByIndex(0);
	sortBox->onItemSelect([this](int index) { onSortBoxSelected(index); });
	panel->add(sortBox);

	orderButton = tgui::Button::create("Asc");
	orderButton->setPosition(178, 37);
	orderButton->setSize(40, 24);
	orderButton->setTextSize(12);
	orderButton->onPress([this]() { toggleOrder(); });
	panel->add(orderButton);

	countLabel = tgui::Label::create();
	styleLabel(countLabel, "Showing 0 / 0", 228, 41, 11);
	panel->add(countLabel);

	focusButton = tgui::Button::create("Focus");
	focusButton->setPosition(468, 37);
	focusButton->setSize(60, 24);
	focusButton->setTextSize(12);
	focusButton->onPress([this]() {
		if (selected_id >= 0)
			pendingFocusId = selected_id;
	});
	panel->add(focusButton);

	infoButton = tgui::Button::create("Info");
	infoButton->setPosition(532, 37);
	infoButton->setSize(68, 24);
	infoButton->setTextSize(12);
	infoButton->onPress([this]() {
		if (selected_id >= 0)
			pendingInfoId = selected_id;
	});
	panel->add(infoButton);

	// --- Table ---------------------------------------------------------------
	listView = tgui::ListView::create();
	listView->setPosition(10, 68);
	listView->setSize("100% - 20", "100% - 78");
	listView->setAutoScroll(false);
	listView->setTextSize(11);
	listView->setHeaderTextSize(11);
	listView->setItemHeight(21);
	listView->setResizableColumns(false);
	for (int c = 0; c < kColumnCount; ++c)
	{
		const bool numeric = (c == 2 || c == 3 || c == 4 || c == 5 || c == 7);
		listView->addColumn(kBaseHeaders[c], kColumnWidths[c],
			numeric ? tgui::HorizontalAlignment::Right : tgui::HorizontalAlignment::Left);
	}
	listView->setColumnExpanded(0, true);
	listView->onItemSelect([this](int index) {
		if (rebuilding)
			return;
		if (index >= 0 && static_cast<size_t>(index) < visibleIds.size())
			selected_id = visibleIds[static_cast<size_t>(index)];
		else
			selected_id = -1;
	});
	listView->onDoubleClick([this](int index) {
		if (index >= 0 && static_cast<size_t>(index) < visibleIds.size())
		{
			selected_id = visibleIds[static_cast<size_t>(index)];
			pendingFocusId = selected_id;
		}
	});
	listView->onHeaderClick([this](int column) { onHeaderClicked(column); });
	panel->add(listView);

	updateHeaders();
}

SystemInsight::SortKey SystemInsight::sortKeyForColumn(int column) const
{
	switch (column)
	{
	case 0: return SortKey::Name;
	case 1: return SortKey::Type;
	case 2: return SortKey::Mass;
	case 3: return SortKey::Radius;
	case 4: return SortKey::Temperature;
	case 5: return SortKey::Speed;
	case 6: return SortKey::Parent;
	case 7: return SortKey::Distance;
	case 8: return SortKey::Life;
	default: return SortKey::Name;
	}
}

int SystemInsight::columnForSortKey(SortKey key) const
{
	switch (key)
	{
	case SortKey::Name: return 0;
	case SortKey::Type: return 1;
	case SortKey::Mass: return 2;
	case SortKey::Radius: return 3;
	case SortKey::Temperature: return 4;
	case SortKey::Speed: return 5;
	case SortKey::Parent: return 6;
	case SortKey::Distance: return 7;
	case SortKey::Life: return 8;
	default: return -1;
	}
}

void SystemInsight::updateHeaders()
{
	if (!listView)
		return;
	const int sortColumn = columnForSortKey(sortKey);
	for (int c = 0; c < kColumnCount; ++c)
	{
		std::string caption = kBaseHeaders[c];
		if (c == sortColumn)
			caption += ascending ? " ^" : " v";
		listView->setColumnText(static_cast<size_t>(c), caption);
	}
}

void SystemInsight::syncSortControls()
{
	if (!sortBox || !orderButton)
		return;
	syncingControls = true;
	sortBox->setSelectedItemByIndex(static_cast<size_t>(sortKey));
	syncingControls = false;
	orderButton->setText(ascending ? "Asc" : "Desc");
	updateHeaders();
}

void SystemInsight::onHeaderClicked(int column)
{
	if (column < 0 || column >= kColumnCount)
		return;
	const SortKey key = sortKeyForColumn(column);
	if (key == sortKey)
		ascending = !ascending;
	else
	{
		sortKey = key;
		ascending = defaultAscendingFor(key);
	}
	syncSortControls();
	resetViewOnNextRefresh = true;
	dirty = true;
}

void SystemInsight::onSortBoxSelected(int index)
{
	if (syncingControls || index < 0 || index > static_cast<int>(SortKey::Id))
		return;
	const SortKey key = static_cast<SortKey>(index);
	if (key == sortKey)
		return;
	sortKey = key;
	ascending = defaultAscendingFor(key);
	syncSortControls();
	resetViewOnNextRefresh = true;
	dirty = true;
}

void SystemInsight::toggleOrder()
{
	ascending = !ascending;
	syncSortControls();
	resetViewOnNextRefresh = true;
	dirty = true;
}

void SystemInsight::rebuildList(bool revealSelection)
{
	rebuilding = true;

	unsigned int oldScroll = 0;
	if (auto* vsb = listView->getVerticalScrollbar())
		oldScroll = vsb->getValue();

	listView->removeAllItems();
	if (!displayedCells.empty())
		listView->addMultipleItems(displayedCells);

	int selectedRow = -1;
	for (size_t i = 0; i < visibleIds.size(); ++i)
	{
		if (visibleIds[i] == selected_id)
		{
			selectedRow = static_cast<int>(i);
			break;
		}
	}
	if (selectedRow >= 0)
		listView->setSelectedItem(static_cast<size_t>(selectedRow));
	else
		listView->deselectItems();

	if (!revealSelection)
	{
		// Data-driven rebuild (a body appeared/vanished): keep the viewport
		// where the user left it instead of snapping to the selection/top.
		if (auto* vsb = listView->getVerticalScrollbar())
			vsb->setValue(oldScroll);
	}

	rebuilding = false;
}

void SystemInsight::refresh(Space& space)
{
	dirty = false;
	refreshClock.restart();

	const auto& planets = space.getPlanets();
	lastPlanetCount = planets.size();
	lastEpoch = space.getSimEpoch();

	std::unordered_map<int, const CelestialBody*> byId;
	byId.reserve(planets.size() * 2 + 1);
	for (const auto& p : planets)
		byId[p.getId()] = &p;

	// Selection is dropped only when its body no longer exists; filters and
	// re-sorts keep it so it can reappear when the filter is relaxed.
	if (selected_id != -1 && byId.find(selected_id) == byId.end())
	{
		selected_id = -1;
		if (pendingFocusId >= 0)
			pendingFocusId = -1;
	}

	const std::string needle = toLowerAscii(searchBox->getText().toStdString());
	const int typeIndex = typeFilter->getSelectedItemIndex();
	const LifeFilter lifeMode = static_cast<LifeFilter>(std::max(0, lifeFilter->getSelectedItemIndex()));
	const bool moonsOnly = moonsOnlyBox->isChecked();
	const bool habitableOnly = habitableBox->isChecked();
	const auto tempUnit = static_cast<TemperatureUnit>(std::max(0, space.temperatureUnitSelector->getSelectedIndex()));

	std::vector<Row> rows;
	rows.reserve(planets.size());

	for (const auto& p : planets)
	{
		Row row;
		row.id = p.getId();
		row.name = p.getName();
		row.nameLower = toLowerAscii(row.name);
		row.type = p.getDisplayName();
		row.typeLower = toLowerAscii(row.type);
		row.bodyType = p.getType();
		row.mass = finiteOr(p.getMass(), 0.0);
		row.radius = finiteOr(p.getRadius(), 0.0);
		row.tempK = finiteOr(p.getTemp(), 0.0);
		row.speed = finiteOr(static_cast<double>(std::hypot(p.getxv(), p.getyv())), 0.0);
		row.lifeLevel = static_cast<int>(p.getLife().getTypeEnum());
		row.habitable = p.getSupportedBiomass() > 0.0;

		int aid = p.getStrongestAttractorId();
		if (aid < 0 || aid == row.id || byId.find(aid) == byId.end())
		{
			// Freshly loaded or never-stepped systems do not have cached attractor
			// ids yet; derive the strongest attractor from current positions so the
			// Parent / Moons-only filters also work while paused.
			double bestForce = -1.0;
			int bestId = -1;
			const double px = p.getx();
			const double py = p.gety();
			for (const auto& other : planets)
			{
				if (other.getId() == row.id)
					continue;
				const double dx = static_cast<double>(other.getx()) - px;
				const double dy = static_cast<double>(other.gety()) - py;
				const double dist2 = std::max(dx * dx + dy * dy, 0.01);
				const double force = G * finiteOr(other.getMass(), 0.0) / dist2;
				if (std::isfinite(force) && force > bestForce)
				{
					bestForce = force;
					bestId = other.getId();
				}
			}
			if (bestId >= 0)
				aid = bestId;
		}
		const CelestialBody* parent = nullptr;
		if (aid >= 0 && aid != row.id)
		{
			const auto it = byId.find(aid);
			if (it != byId.end())
				parent = it->second;
		}
		if (parent)
		{
			row.parentId = aid;
			row.hasParent = true;
			row.parentName = parent->getName();
			row.parentLower = toLowerAscii(row.parentName);
			row.parentDist = finiteOr(std::hypot(static_cast<double>(p.getx()) - parent->getx(),
				static_cast<double>(p.gety()) - parent->gety()), 0.0);
			// A moon is a planet-sized body whose strongest attractor is another
			// planet-sized body (stars/remnants are never moons even when a nearby
			// planet happens to be their strongest attractor).
			const BodyType pt = parent->getType();
			const bool selfIsPlanet = (row.bodyType == ROCKY || row.bodyType == TERRESTRIAL || row.bodyType == GASGIANT);
			const bool parentIsPlanet = (pt == ROCKY || pt == TERRESTRIAL || pt == GASGIANT);
			row.isMoon = selfIsPlanet && parentIsPlanet;
		}
		else
		{
			row.parentName = "-";
			row.parentLower = "";
		}

		// --- filters ---
		if (typeIndex > 0 && static_cast<int>(row.bodyType) != typeIndex - 1)
			continue;
		switch (lifeMode)
		{
		case LifeFilter::Lifeless:
			if (row.lifeLevel != NONE) continue;
			break;
		case LifeFilter::Living:
			if (row.lifeLevel < SINGLECELL || row.lifeLevel > MULTICELL_COMPLEX) continue;
			break;
		case LifeFilter::Civilization:
			if (row.lifeLevel < INTELLIGENT_TRIBAL) continue;
			break;
		case LifeFilter::Any:
		default:
			break;
		}
		if (moonsOnly && !row.isMoon)
			continue;
		if (habitableOnly && !row.habitable)
			continue;

		const std::string& civName = p.getLife().getCivName();
		row.searchText = row.nameLower;
		if (row.lifeLevel >= INTELLIGENT_TRIBAL && !civName.empty())
			row.searchText += "\n" + toLowerAscii(civName);
		if (!needle.empty() && row.searchText.find(needle) == std::string::npos)
			continue;

		// --- display cells ---
		std::string lifeText = shortLifeLabel(static_cast<lType>(row.lifeLevel));
		if (row.lifeLevel >= INTELLIGENT_TRIBAL && !civName.empty())
			lifeText += " " + civName;

		const std::string tempText = std::isfinite(p.getTemp())
			? Space::temperature_info_string(p.getTemp(), tempUnit)
			: "-";

		row.cells = {
			tgui::String(row.name),
			tgui::String(row.type),
			tgui::String(fmtFixed(row.mass, 2)),
			tgui::String(fmtFixed(row.radius, 1)),
			tgui::String(tempText),
			tgui::String(fmtFixed(row.speed, 3)),
			tgui::String(row.parentName),
			tgui::String(row.hasParent ? fmtFixed(row.parentDist, 1) : "-"),
			tgui::String(lifeText)
		};
		rows.push_back(std::move(row));
	}

	const SortKey key = sortKey;
	const bool asc = ascending;
	std::stable_sort(rows.begin(), rows.end(), [key, asc](const Row& a, const Row& b) {
		// Bodies without a parent always sink to the bottom of Parent/Distance sorts.
		if (key == SortKey::Parent || key == SortKey::Distance)
		{
			if (a.hasParent != b.hasParent)
				return a.hasParent;
		}

		int cmp = 0;
		switch (key)
		{
		case SortKey::Name:        cmp = compareStrings(a.nameLower, b.nameLower); break;
		case SortKey::Type:        cmp = compareStrings(a.typeLower, b.typeLower); break;
		case SortKey::Mass:        cmp = compareDoubles(a.mass, b.mass); break;
		case SortKey::Radius:      cmp = compareDoubles(a.radius, b.radius); break;
		case SortKey::Temperature: cmp = compareDoubles(a.tempK, b.tempK); break;
		case SortKey::Speed:       cmp = compareDoubles(a.speed, b.speed); break;
		case SortKey::Parent:      cmp = compareStrings(a.parentLower, b.parentLower);
			if (cmp == 0) cmp = compareDoubles(a.parentDist, b.parentDist);
			break;
		case SortKey::Distance:    cmp = compareDoubles(a.parentDist, b.parentDist); break;
		case SortKey::Life:        cmp = (a.lifeLevel < b.lifeLevel) ? -1 : (a.lifeLevel > b.lifeLevel ? 1 : 0); break;
		case SortKey::Id:          cmp = (a.id < b.id) ? -1 : (a.id > b.id ? 1 : 0); break;
		}
		if (cmp == 0)
			return a.id < b.id; // stable tie-breaker: rows never jitter between refreshes
		return asc ? (cmp < 0) : (cmp > 0);
	});

	std::vector<int> newIds;
	std::vector<std::vector<tgui::String>> newCells;
	newIds.reserve(rows.size());
	newCells.reserve(rows.size());
	for (auto& row : rows)
	{
		newIds.push_back(row.id);
		newCells.push_back(std::move(row.cells));
	}

	countLabel->setText("Showing " + std::to_string(newIds.size()) + " / " + std::to_string(planets.size()));

	const bool resetView = resetViewOnNextRefresh;
	resetViewOnNextRefresh = false;

	if (newIds != visibleIds)
	{
		visibleIds = std::move(newIds);
		displayedCells = std::move(newCells);
		rebuildList(resetView);
	}
	else
	{
		// Same rows in the same order: only patch cells whose text changed.
		for (size_t i = 0; i < displayedCells.size(); ++i)
		{
			if (displayedCells[i] != newCells[i])
			{
				displayedCells[i] = std::move(newCells[i]);
				listView->changeItem(i, displayedCells[i]);
			}
		}
	}
}

void SystemInsight::update(Space& space, sf::View& view, const sf::RenderWindow& window)
{
	if (!panel)
		return;

	if (space.config.system_insight != panel->isVisible())
		set_open(space.config.system_insight);

	// Deferred actions (run here so the latest camera view is available).
	if (pendingFocusId >= 0)
	{
		const int id = pendingFocusId;
		pendingFocusId = -1;
		if (const CelestialBody* target = space.findPlanetPtr(id))
		{
			space.object_tracker.deactivate();

			const sf::Vector2f screenSize(static_cast<float>(window.getSize().x), static_cast<float>(window.getSize().y));
			sf::Vector2f anchor = screenSize * 0.5f;
			if (panel->isVisible() && screenSize.x > 0.0f && screenSize.y > 0.0f)
			{
				const sf::Vector2f p = panel->getAbsolutePosition();
				const sf::Vector2f s = panel->getSize();
				const bool centerCovered = anchor.x >= p.x - 4.0f && anchor.x <= p.x + s.x + 4.0f &&
					anchor.y >= p.y - 4.0f && anchor.y <= p.y + s.y + 4.0f;
				if (centerCovered)
				{
					// On small windows the floating panel can cover the screen center;
					// center the body in the largest unobstructed region instead.
					float bestArea = 0.0f;
					sf::FloatRect best(anchor.x, anchor.y, 0.0f, 0.0f);
					auto consider = [&](float left, float top, float right, float bottom) {
						left = std::max(0.0f, left);
						top = std::max(0.0f, top);
						right = std::min(screenSize.x, right);
						bottom = std::min(screenSize.y, bottom);
						const float w = right - left;
						const float h = bottom - top;
						if (w > 40.0f && h > 40.0f && w * h > bestArea)
						{
							bestArea = w * h;
							best = sf::FloatRect(left, top, w, h);
						}
					};
					consider(0.0f, 0.0f, p.x - 4.0f, screenSize.y);
					consider(p.x + s.x + 4.0f, 0.0f, screenSize.x, screenSize.y);
					consider(0.0f, 0.0f, screenSize.x, p.y - 4.0f);
					consider(0.0f, p.y + s.y + 4.0f, screenSize.x, screenSize.y);
					if (bestArea > 0.0f)
						anchor = { best.left + best.width * 0.5f, best.top + best.height * 0.5f };
				}
			}
			if (screenSize.x > 0.0f && screenSize.y > 0.0f)
			{
				const float scaleX = view.getSize().x / screenSize.x;
				const float scaleY = view.getSize().y / screenSize.y;
				const float dx = (anchor.x - screenSize.x * 0.5f) * scaleX;
				const float dy = (anchor.y - screenSize.y * 0.5f) * scaleY;
				view.setCenter(target->getx() - dx, target->gety() - dy);
			}
			else
			{
				view.setCenter(target->getx(), target->gety());
			}
		}
	}
	if (pendingInfoId >= 0)
	{
		const int id = pendingInfoId;
		pendingInfoId = -1;
		if (space.findPlanetPtr(id))
			space.object_info.activate(id);
	}

	if (!panel->isVisible())
		return;

	const bool structureChanged = space.getPlanets().size() != lastPlanetCount || space.getSimEpoch() != lastEpoch;
	if (dirty || structureChanged || refreshClock.getElapsedTime().asSeconds() >= kRefreshIntervalSeconds)
		refresh(space);
}

void SystemInsight::render(Space& space, sf::RenderWindow& window, const sf::View& worldView)
{
	if (!panel || !panel->isVisible() || selected_id < 0)
		return;

	const CelestialBody* target = space.findPlanetPtr(selected_id);
	if (!target)
		return;

	const sf::Vector2f screenSize(static_cast<float>(window.getSize().x), static_cast<float>(window.getSize().y));
	if (screenSize.x <= 0.0f || screenSize.y <= 0.0f)
		return;

	const sf::Vector2f worldPos(target->getx(), target->gety());
	const sf::Vector2i pxI = window.mapCoordsToPixel(worldPos, worldView);
	const sf::Vector2f px(static_cast<float>(pxI.x), static_cast<float>(pxI.y));

	const float upp = worldView.getSize().x / screenSize.x; // world units per screen pixel
	const float pulse = 0.5f + 0.5f * std::sin(pulseClock.getElapsedTime().asSeconds() * 4.5f);

	const bool onScreen = px.x >= 0.0f && px.x <= screenSize.x && px.y >= 0.0f && px.y <= screenSize.y;

	const sf::View previousView = window.getView();

	if (onScreen)
	{
		// --- world-space marker around the body ---
		const float bodyRadius = std::max(static_cast<float>(target->getRadius()), 0.5f);
		const float halfWorld = std::max(bodyRadius * 1.45f + 5.0f * upp, 12.0f * upp);
		const float thickness = 2.0f * upp;

		window.setView(worldView);

		const float ringRadius = halfWorld * (1.0f + 0.05f * (pulse * 2.0f - 1.0f));
		sf::CircleShape ring(ringRadius, 48);
		ring.setOrigin(ringRadius, ringRadius);
		ring.setPosition(worldPos);
		ring.setFillColor(sf::Color::Transparent);
		ring.setOutlineColor(sf::Color(90, 235, 255, static_cast<sf::Uint8>(110 + 90 * pulse)));
		ring.setOutlineThickness(1.4f * upp);
		window.draw(ring);

		sf::VertexArray brackets(sf::PrimitiveType::Quads);
		const float bracketLen = halfWorld * 0.42f;
		const sf::Color bracketColor(240, 250, 255, 235);
		auto addCorner = [&](float sx, float sy) {
			const sf::Vector2f c(worldPos.x + sx * halfWorld, worldPos.y + sy * halfWorld);
			addThickSegment(brackets, c, { c.x - sx * bracketLen, c.y }, thickness, bracketColor);
			addThickSegment(brackets, c, { c.x, c.y - sy * bracketLen }, thickness, bracketColor);
		};
		addCorner(1.0f, 1.0f);
		addCorner(1.0f, -1.0f);
		addCorner(-1.0f, 1.0f);
		addCorner(-1.0f, -1.0f);
		window.draw(brackets);

		// --- screen-space name pill next to the marker ---
		window.setView(window.getDefaultView());
		if (m_fontLoaded)
		{
			TextBox tb = makeTextBox(m_font, target->getName(), 12);
			const float halfPx = halfWorld / upp;
			sf::Vector2f topLeft(px.x + halfPx + 8.0f, px.y - halfPx - tb.size.y - 2.0f);
			topLeft.x = std::clamp(topLeft.x, 4.0f, std::max(4.0f, screenSize.x - tb.size.x - 4.0f));
			topLeft.y = std::clamp(topLeft.y, 4.0f, std::max(4.0f, screenSize.y - tb.size.y - 4.0f));
			drawTextBox(window, tb, topLeft, 235);
		}
	}
	else
	{
		// --- off-screen pointer clamped to the nearest screen edge ---
		const sf::Vector2f center = worldView.getCenter();
		sf::Vector2f dir = px - screenSize * 0.5f;
		float len = std::hypot(dir.x, dir.y);
		if (len < 1e-4f)
		{
			dir = { 1.0f, 0.0f };
			len = 1.0f;
		}
		dir /= len;

		const float margin = 36.0f;
		const sf::Vector2f c = screenSize * 0.5f;
		float tx = std::numeric_limits<float>::max();
		float ty = std::numeric_limits<float>::max();
		if (dir.x > 1e-6f) tx = (screenSize.x - margin - c.x) / dir.x;
		else if (dir.x < -1e-6f) tx = (margin - c.x) / dir.x;
		if (dir.y > 1e-6f) ty = (screenSize.y - margin - c.y) / dir.y;
		else if (dir.y < -1e-6f) ty = (margin - c.y) / dir.y;
		const float tEdge = std::max(0.0f, std::min(tx, ty));
		const sf::Vector2f edge = c + dir * tEdge;
		const sf::Vector2f perp(-dir.y, dir.x);

		const double distFromView = std::hypot(static_cast<double>(target->getx()) - center.x,
			static_cast<double>(target->gety()) - center.y);
		std::string label = target->getName() + "  -  " +
			std::to_string(static_cast<long long>(std::llround(distFromView))) + " u";

		window.setView(window.getDefaultView());

		// Pulse dot / ring at the edge anchor.
		const float dotRadius = 3.5f + 0.8f * pulse;
		sf::CircleShape dot(dotRadius, 20);
		dot.setOrigin(dotRadius, dotRadius);
		dot.setPosition(edge);
		dot.setFillColor(sf::Color(90, 235, 255, static_cast<sf::Uint8>(190 + 50 * pulse)));
		window.draw(dot);

		// Arrow pointing toward the off-screen body.
		const float tipDist = 12.0f + 2.5f * pulse;
		sf::ConvexShape arrow(3);
		arrow.setPoint(0, edge + dir * tipDist);
		arrow.setPoint(1, edge + dir * 3.0f + perp * 6.0f);
		arrow.setPoint(2, edge + dir * 3.0f - perp * 6.0f);
		arrow.setFillColor(sf::Color(90, 235, 255, static_cast<sf::Uint8>(200 + 55 * pulse)));
		arrow.setOutlineColor(sf::Color(240, 250, 255, 220));
		arrow.setOutlineThickness(1.0f);
		window.draw(arrow);

		if (m_fontLoaded)
		{
			TextBox tb = makeTextBox(m_font, label, 12);
			const float halfExtentAlongDir = (std::abs(dir.x) * tb.size.x + std::abs(dir.y) * tb.size.y) * 0.5f;
			const sf::Vector2f labelCenter = edge - dir * (20.0f + halfExtentAlongDir);
			sf::Vector2f topLeft(labelCenter.x - tb.size.x * 0.5f, labelCenter.y - tb.size.y * 0.5f);
			topLeft.x = std::clamp(topLeft.x, 4.0f, std::max(4.0f, screenSize.x - tb.size.x - 4.0f));
			topLeft.y = std::clamp(topLeft.y, 4.0f, std::max(4.0f, screenSize.y - tb.size.y - 4.0f));
			drawTextBox(window, tb, topLeft, 255);
		}
	}

	window.setView(previousView);
}
