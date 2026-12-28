#include "object_info.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include "Space.h"
#include "diagnostics.h"
#include "input.h"
#include <iomanip>
#include <limits>
#include <sstream>

namespace
{
	// Fixed-width, auto-height Object Info layout. The width never depends on the
	// live values or text length, so numeric digits changing cannot make it jitter.
	constexpr float kInfoTextPadding = 6.0f;
	constexpr float kInfoClientWidth = 296.0f;
	constexpr float kInfoContentWidth = kInfoClientWidth - 2.0f * kInfoTextPadding; // 284
	constexpr float kInfoLabelColumnWidth = 84.0f;
	constexpr float kInfoValueX = kInfoTextPadding + kInfoLabelColumnWidth;           // 90
	constexpr float kInfoValueWidth = kInfoClientWidth - kInfoValueX - kInfoTextPadding; // 200
	constexpr float kInfoRowHeight = 17.0f;
	constexpr float kInfoSeparatorHeight = 1.0f;
	constexpr float kInfoGapAfterName = 4.0f;
	constexpr float kInfoGapAfterDesc = 4.0f;
	constexpr float kInfoGapAroundSeparator = 4.0f;
	constexpr float kInfoGapBeforeFlavor = 3.0f;
	constexpr float kInfoBottomMargin = 78.0f; // clears the 3-row event ticker (top edge at 100% - 64)
	constexpr size_t kInfoMaxRows = 10;        // 7 stat rows + up to 3 atmosphere/life rows

	void setInfoLabelText(tgui::Label::Ptr& label, std::string& cache, const std::string& text)
	{
		if (cache == text)
			return;
		cache = text;
		label->setText(cache);
	}
}

// Helper for double to string with precision
static std::string d2s(double d, int precision = 2) {
    std::stringstream ss;
    ss << std::fixed << std::setprecision(precision) << d;
    return ss.str();
}

ObjectInfo::ObjectInfo()
{
	diag::loadAppFont(font);
	text.setFont(font);
}

bool ObjectInfo::is_active() const
{
	return target_id != -1;
}

void ObjectInfo::deactivate()
{
	target_id = -1;
	m_partner.clear();
	if (m_space) m_space->trail.clear();
	if (panel)
		panel->setVisible(false);
	if (m_infoWindow)
		m_infoWindow->setVisible(false);
}

void ObjectInfo::activate(int new_target_id)
{
	if (target_id != new_target_id)
		m_partner.clear();
	target_id = new_target_id;
	// Switching focus starts a fresh trail for the new object.
	if (m_space) m_space->trail.clear();
}

int findStrongestAttractor(const std::vector<Planet>& planets, const Planet& target)
{
	int strongest = -1;
	double strongestPull = 0.0;
	for (const Planet& p : planets)
	{
		if (p.getId() == target.getId() || p.isMarkedForRemoval())
			continue;
		const double distance = p.getDist(target);
		const double pull = p.getMass() / std::max(distance * distance, 0.01);
		if (pull > strongestPull)
		{
			strongest = p.getId();
			strongestPull = pull;
		}
	}
	return strongest;
}

void SteadyPartner::update(int strongest, bool currentExists, double seconds)
{
	if (!currentExists || strongest == -1)
	{
		current = strongest;
		rival = -1;
		return;
	}
	if (strongest == current)
	{
		rival = -1;
		return;
	}
	if (strongest != rival)
	{
		rival = strongest;
		rivalSeconds = 0.0;
		return;
	}
	rivalSeconds += seconds;
	if (rivalSeconds >= SWITCH_SECONDS)
	{
		current = rival;
		rival = -1;
	}
}

void ObjectInfo::updatePartner(Space& space)
{
	const double seconds = m_partnerClock.restart().asSeconds();
	const Planet* target = space.findPlanetPtr(target_id);
	if (!target || !space.config.gravity_enabled)
	{
		m_partner.clear();
		return;
	}
	m_partner.update(findStrongestAttractor(space.getPlanets(), *target),
		space.findPlanetPtr(m_partner.get()) != nullptr, seconds);
}

std::optional<LagrangePair> ObjectInfo::lagrangePair(const Space& space) const
{
	const Planet* target = nullptr;
	const Planet* partner = nullptr;
	std::vector<lagrange::Body> others;
	auto toBody = [](const Planet& p) {
		return lagrange::Body{ p.getx(), p.gety(), p.getxv(), p.getyv(), p.getMass(), p.getRadius() };
	};
	for (const Planet& p : space.getPlanets())
	{
		if (p.getId() == target_id) target = &p;
		else if (p.getId() == m_partner.get()) partner = &p;
		else if (!p.isMarkedForRemoval()) others.push_back(toBody(p));
	}
	if (!target || !partner)
		return std::nullopt;

	// The id decides for equal masses, so that selecting the other one changes nothing.
	const bool targetIsPrimary = target->getMass() != partner->getMass()
		? target->getMass() > partner->getMass() : target->getId() < partner->getId();
	const Planet& primary = targetIsPrimary ? *target : *partner;
	const Planet& secondary = targetIsPrimary ? *partner : *target;
	return LagrangePair{ primary.getId(), secondary.getId(), primary.getDist(secondary),
		lagrange::points(toBody(primary), toBody(secondary), others) };
}

void ObjectInfo::set_visible(bool visible)
{
	if (panel)
	{
		panel->setVisible(visible && target_id != -1);
	}
}

void ObjectInfo::setup(Space& space, tgui::Gui& gui)
{
	m_space = &space;

	m_infoWindow = tgui::ChildWindow::create("Object Info");
	m_infoWindow->setPosition(5, "100% - 350");
	m_infoWindow->setVisible(false);
	m_infoWindow->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);
	m_infoWindow->onClose([this]() { deactivate(); });
	gui.add(m_infoWindow, "object_info");

	const sf::Color labelColor(70, 70, 70);
	const sf::Color valueColor(0, 0, 0);
	const sf::Color bodyColor(45, 45, 45);
	const sf::Color separatorColor(205, 205, 205);

	auto makeLabel = [&](int textSize, const sf::Color& color, bool bold, float maxWidth) {
		auto label = tgui::Label::create();
		label->setTextSize(textSize);
		label->setAutoSize(true);
		if (maxWidth > 0.0f)
			label->setMaximumTextWidth(maxWidth);
		if (bold)
			label->getRenderer()->setTextStyle(tgui::TextStyle::Bold);
		label->getRenderer()->setTextColor(color);
		m_infoWindow->add(label);
		return label;
	};

	m_infoNameLabel = makeLabel(13, valueColor, true, kInfoContentWidth);
	m_infoDescLabel = makeLabel(12, bodyColor, false, kInfoContentWidth);
	m_infoNameLabel->setWidgetName("object_info_name");
	m_infoDescLabel->setWidgetName("object_info_description");

	auto makeSeparator = [&]() {
		auto sep = tgui::Panel::create();
		sep->setSize(kInfoContentWidth, kInfoSeparatorHeight);
		sep->getRenderer()->setBackgroundColor(separatorColor);
		sep->setVisible(false);
		m_infoWindow->add(sep);
		return sep;
	};
	m_infoSepStats = makeSeparator();
	m_infoSepLife = makeSeparator();
	m_infoSepStats->setWidgetName("object_info_line_1");
	m_infoSepLife->setWidgetName("object_info_line_2");

	m_infoRows.reserve(kInfoMaxRows);
	for (size_t i = 0; i < kInfoMaxRows; ++i)
	{
		InfoRow row;
		row.label = makeLabel(12, labelColor, false, kInfoLabelColumnWidth);
		row.value = makeLabel(12, valueColor, false, kInfoValueWidth);
		row.label->setWidgetName("object_info_label_" + std::to_string(i + 1));
		row.value->setWidgetName("object_info_value_" + std::to_string(i + 1));
		row.label->setVisible(false);
		row.value->setVisible(false);
		m_infoRows.push_back(std::move(row));
	}

	m_infoFlavorLabel = makeLabel(12, bodyColor, false, kInfoContentWidth);
	m_infoFlavorLabel->setWidgetName("object_info_flavor");
	m_infoFlavorLabel->setVisible(false);

	panel = tgui::ChildWindow::create("Object Editor");
	panel->setPosition("100% - 230", 100);
	panel->setVisible(false);
	panel->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);
	panel->onClose([this]() { deactivate(); });
	gui.add(panel, "object_editor");

		float y = 5;
		float labelWidth = 65;
		float boxX = 70;
		float boxWidth = 120;
		float rowHeight = 24;

		auto addRow = [&](const std::string& labelText, const std::string& name, tgui::EditBox::Ptr& box, bool numeric = true) {
			auto label = tgui::Label::create(labelText);
			label->setPosition(5, y + 2);
			label->setSize(labelWidth, 18);
			label->getRenderer()->setTextColor(sf::Color::Black);
			label->setTextSize(12);
			panel->add(label, name + "_label");

			box = tgui::EditBox::create();
			box->setPosition(boxX, y);
			box->setSize(boxWidth, 20);
			box->setTextSize(12);
			if (numeric)
				box->setInputValidator(tgui::EditBox::Validator::Float);
			// Hotkeys work again after Enter.
			box->onReturnKeyPress([edited = box.get()] { edited->setFocused(false); });
			panel->add(box, name);
			y += rowHeight;
		};

	addRow("Name:", "edit_name", nameBox, false);
	nameBox->onReturnKeyPress([this](const tgui::String& val) {
		if (m_space && target_id != -1) {
			if (auto* p = m_space->findPlanetPtr(target_id)) {
				p->setName(val.toStdString());
			}
		}
	});

	addRow("Mass:", "edit_mass", massBox);
	massBox->onReturnKeyPress([this](const tgui::String& val) {
		if (m_space && target_id != -1) {
			if (auto* p = m_space->findPlanetPtr(target_id)) {
				try {
					p->setMass(std::stod(val.toStdString()));
					p->updateRadiAndType(); // Update radius and type based on mass
				} catch (...) { diag::warn("Editor", "Invalid number ignored", "Mass"); }
			}
		}
	});

	addRow("Temp (K):", "edit_temperature", tempBox);
	tempBox->onReturnKeyPress([this](const tgui::String& val) {
		if (m_space && target_id != -1) {
			if (auto* p = m_space->findPlanetPtr(target_id)) {
				try {
					p->setTemp(std::stod(val.toStdString()));
				} catch (...) { diag::warn("Editor", "Invalid number ignored", "Temp"); }
			}
		}
	});

	addRow("Pos X:", "edit_x", xBox);
	xBox->onReturnKeyPress([this](const tgui::String& val) {
		if (m_space && target_id != -1) {
			if (auto* p = m_space->findPlanetPtr(target_id)) {
				try {
					sf::Vector2f pos = p->getPosition();
					pos.x = std::stod(val.toStdString());
					p->setPosition(pos);
				} catch (...) { diag::warn("Editor", "Invalid number ignored", "Pos X"); }
			}
		}
	});

	addRow("Pos Y:", "edit_y", yBox);
	yBox->onReturnKeyPress([this](const tgui::String& val) {
		if (m_space && target_id != -1) {
			if (auto* p = m_space->findPlanetPtr(target_id)) {
				try {
					sf::Vector2f pos = p->getPosition();
					pos.y = std::stod(val.toStdString());
					p->setPosition(pos);
				} catch (...) { diag::warn("Editor", "Invalid number ignored", "Pos Y"); }
			}
		}
	});

	addRow("Vel X:", "edit_xv", vxBox);
	vxBox->onReturnKeyPress([this](const tgui::String& val) {
		if (m_space && target_id != -1) {
			if (auto* p = m_space->findPlanetPtr(target_id)) {
				try {
					sf::Vector2f vel = p->getVelocity();
					vel.x = std::stod(val.toStdString());
					p->setVelocity(vel);
				} catch (...) { diag::warn("Editor", "Invalid number ignored", "Vel X"); }
			}
		}
	});

	addRow("Vel Y:", "edit_yv", vyBox);
	vyBox->onReturnKeyPress([this](const tgui::String& val) {
		if (m_space && target_id != -1) {
			if (auto* p = m_space->findPlanetPtr(target_id)) {
				try {
					sf::Vector2f vel = p->getVelocity();
					vel.y = std::stod(val.toStdString());
					p->setVelocity(vel);
				} catch (...) { diag::warn("Editor", "Invalid number ignored", "Vel Y"); }
			}
		}
	});

	addRow("Atmo:", "edit_atmosphere", atmoBox);
	atmoBox->onReturnKeyPress([this](const tgui::String& val) {
		if (m_space && target_id != -1) {
			if (auto* p = m_space->findPlanetPtr(target_id)) {
				try {
					p->setAtmosphere(std::stod(val.toStdString()));
				} catch (...) { diag::warn("Editor", "Invalid number ignored", "Atmo"); }
			}
		}
	});

	addRow("Atmo Pot:", "edit_atmosphere_potential", atmoPotBox);
	atmoPotBox->onReturnKeyPress([this](const tgui::String& val) {
		if (m_space && target_id != -1) {
			if (auto* p = m_space->findPlanetPtr(target_id)) {
				try {
					p->setAtmospherePotensial(std::stod(val.toStdString()));
				} catch (...) { diag::warn("Editor", "Invalid number ignored", "Atmo Pot"); }
			}
		}
	});

	auto lifeLabel = tgui::Label::create("Life Level:");
	lifeLabel->setPosition(5, y + 2);
	lifeLabel->setSize(labelWidth, 18);
	lifeLabel->getRenderer()->setTextColor(sf::Color::Black);
	lifeLabel->setTextSize(12);
	panel->add(lifeLabel, "edit_life_label");

	lifeLevelSelector = tgui::ComboBox::create();
	lifeLevelSelector->setPosition(boxX, y);
	lifeLevelSelector->setSize(boxWidth, 20);
	lifeLevelSelector->setTextSize(12);
	lifeLevelSelector->addItem("Lifeless");
	lifeLevelSelector->addItem("Unicellular");
	lifeLevelSelector->addItem("Multicellular (S)");
	lifeLevelSelector->addItem("Multicellular (C)");
	lifeLevelSelector->addItem("Tribal");
	lifeLevelSelector->addItem("Global");
	lifeLevelSelector->addItem("Interplanetary");
	lifeLevelSelector->addItem("Colony");
	lifeLevelSelector->onItemSelect([this](const tgui::String& item) {
		if (m_space && target_id != -1 && !ignore_change_signals) {
			if (auto* p = m_space->findPlanetPtr(target_id)) {
				if (item == "Lifeless") p->setLifeLevel(lType::NONE);
				else if (item == "Unicellular") p->setLifeLevel(lType::SINGLECELL);
				else if (item == "Multicellular (S)") p->setLifeLevel(lType::MULTICELL_SIMPLE);
				else if (item == "Multicellular (C)") p->setLifeLevel(lType::MULTICELL_COMPLEX);
				else if (item == "Tribal") p->setLifeLevel(lType::INTELLIGENT_TRIBAL);
				else if (item == "Global") p->setLifeLevel(lType::INTELLIGENT_GLOBAL);
				else if (item == "Interplanetary") p->setLifeLevel(lType::INTELLIGENT_INTERPLANETARY);
				else if (item == "Colony") p->setLifeLevel(lType::COLONY);
			}
		}
	});
	panel->add(lifeLevelSelector, "edit_life");
	y += rowHeight;

	panel->setSize(200, y + 25);
}

bool ObjectInfo::is_typing() const
{
	if (!panel || !panel->isVisible()) return false;

	if (nameBox && nameBox->isFocused()) return true;
	if (massBox && massBox->isFocused()) return true;
	if (tempBox && tempBox->isFocused()) return true;
	if (xBox && xBox->isFocused()) return true;
	if (yBox && yBox->isFocused()) return true;
	if (vxBox && vxBox->isFocused()) return true;
	if (vyBox && vyBox->isFocused()) return true;
	if (atmoBox && atmoBox->isFocused()) return true;
	if (atmoPotBox && atmoPotBox->isFocused()) return true;
	return false;
}

bool ObjectInfo::is_focused(sf::RenderWindow& window) const
{
	if (!panel || !panel->isVisible()) return false;

	if (input::isMouseDown(sf::Mouse::Left))
		m_lastInteractionClock.restart();

	if (is_typing()) return true;

	if (lifeLevelSelector) {
		if (lifeLevelSelector->isFocused()) return true;
		
		// Fallback: if isFocused() doesn't work well for ComboBox in this version of TGUI
		// we check if mouse is over it while the panel is visible.
		sf::Vector2i mousePos = input::mousePosition(window);
		if (lifeLevelSelector->isMouseOnWidget(sf::Vector2f(mousePos.x, mousePos.y)))
			return true;
	}
	
	return false;
}

void ObjectInfo::update_ui_values(Space& space, sf::RenderWindow& window)
{
	if (target_id == -1 || !panel || !panel->isVisible()) return;

	Planet* target = space.findPlanetPtr(target_id);
	if (!target) {
		deactivate();
		return;
	}

	if (!nameBox->isFocused()) nameBox->setText(target->getName());
	if (!massBox->isFocused()) massBox->setText(d2s(target->getMass()));
	if (!tempBox->isFocused()) tempBox->setText(d2s(target->getTemp()));
	if (!xBox->isFocused()) xBox->setText(d2s(target->getx()));
	if (!yBox->isFocused()) yBox->setText(d2s(target->gety()));
	if (!vxBox->isFocused()) vxBox->setText(d2s(target->getxv(), 4));
	if (!vyBox->isFocused()) vyBox->setText(d2s(target->getyv(), 4));
	if (!atmoBox->isFocused()) atmoBox->setText(d2s(target->getCurrentAtmosphere()));
	if (!atmoPotBox->isFocused()) atmoPotBox->setText(d2s(target->getAtmospherePotensial()));

	const auto curr_val = lifeLevelSelector->getSelectedItemIndex();
	const auto new_val = static_cast<int>(target->getLife().getTypeEnum());
	
	// Ugly fix: If the user has interacted with the mouse in the last second, don't update the box
	bool recentlyInteracted = m_lastInteractionClock.getElapsedTime().asSeconds() < 1.0f;

	if (lifeLevelSelector && !is_focused(window) && !recentlyInteracted && curr_val != new_val)
	{
		ignore_change_signals = true;
		lifeLevelSelector->setSelectedItemByIndex(new_val);
		ignore_change_signals = false;
	}
}

void ObjectInfo::update_info_text()
{
	if (!m_infoNameLabel || !m_space || target_id == -1) return;

	Planet* target = m_space->findPlanetPtr(target_id);
	if (!target) return;

	const auto selected_temp_unit = static_cast<TemperatureUnit>(m_space->temperatureUnitSelector->getSelectedIndex());

	struct RowData
	{
		std::string label;
		std::string value;
	};
	std::vector<RowData> statRows;
	std::vector<RowData> lifeRows;
	statRows.reserve(7);
	lifeRows.reserve(3);

	statRows.push_back({ "Type", target->getDisplayName() });
	statRows.push_back({ "Radius", std::to_string(static_cast<int>(target->getRadius())) });
	statRows.push_back({ "Mass", std::to_string(static_cast<int>(target->getMass())) });
	{
		std::ostringstream s;
		s << std::fixed << std::setprecision(2) << std::hypot(target->getxv(), target->getyv());
		statRows.push_back({ "Speed", s.str() });
	}
	statRows.push_back({ "Temperature", Space::temperature_info_string(target->getTemp(), selected_temp_unit) });

	Planet* target_parent = m_space->findPlanetPtr(m_partner.get());
	if (target_parent)
		statRows.push_back({ "Distance", std::to_string(static_cast<int>(std::hypot(target->getx() - target_parent->getx(),
			target->gety() - target_parent->gety()))) });

	if (target->hasFuel() || target->isFuelDepleted())
	{
		int pct = static_cast<int>(target->fuelFraction() * 100.0);
		statRows.push_back({ "Fuel", std::to_string(pct) + "%" });
	}

	const bool hasLife = target->getLife().getTypeEnum() != 0;
	const bool isTerrestrial = target->getType() == TERRESTRIAL;
	if (isTerrestrial)
	{
		lifeRows.push_back({ "Atmosphere", std::to_string((int)target->getCurrentAtmosphere()) + " / " +
			std::to_string((int)target->getAtmospherePotensial()) + " kPa" });
	}
	if (hasLife)
	{
		lifeRows.push_back({ "Biomass", std::to_string((int)target->getLife().getBmass()) + " MT" });
		lifeRows.push_back({ "Life", target->getLife().getTypeString() });
	}

	// Existing flavor behavior is preserved: lifeless terrestrial worlds keep the
	// generic "Lifeless planet..." text and living worlds keep their life/civ text.
	std::string flavorText;
	if (hasLife || isTerrestrial)
		flavorText = target->getFlavorTextLife();

	setInfoLabelText(m_infoNameLabel, m_infoNameText, target->getName());
	setInfoLabelText(m_infoDescLabel, m_infoDescText, target->getObjectDescription());
	setInfoLabelText(m_infoFlavorLabel, m_infoFlavorText, flavorText);

	const size_t totalRows = statRows.size() + lifeRows.size();
	for (size_t i = 0; i < m_infoRows.size(); ++i)
	{
		InfoRow& row = m_infoRows[i];
		if (i >= totalRows)
		{
			row.label->setVisible(false);
			row.value->setVisible(false);
			continue;
		}
		const RowData& data = (i < statRows.size()) ? statRows[i] : lifeRows[i - statRows.size()];
		setInfoLabelText(row.label, row.labelText, data.label);
		setInfoLabelText(row.value, row.valueText, data.value);
		row.label->setVisible(true);
		row.value->setVisible(true);
	}

	// --- Layout: fixed client width, content-driven height -------------------
	float y = kInfoTextPadding;

	m_infoNameLabel->setPosition(kInfoTextPadding, y);
	y += m_infoNameLabel->getSize().y + kInfoGapAfterName;

	m_infoDescLabel->setPosition(kInfoTextPadding, y);
	y += m_infoDescLabel->getSize().y + kInfoGapAfterDesc;

	// Separator between the description header and the stats block.
	m_infoSepStats->setPosition(kInfoTextPadding, std::floor(y));
	m_infoSepStats->setSize(kInfoContentWidth, kInfoSeparatorHeight);
	m_infoSepStats->setVisible(true);
	y += kInfoSeparatorHeight + kInfoGapAroundSeparator;

	auto placeRows = [&](size_t startIndex, const std::vector<RowData>& rows) {
		for (size_t i = 0; i < rows.size(); ++i)
		{
			InfoRow& row = m_infoRows[startIndex + i];
			row.label->setPosition(kInfoTextPadding, y);
			row.value->setPosition(kInfoValueX, y);
			const float rowH = std::max(kInfoRowHeight, std::max(row.label->getSize().y, row.value->getSize().y));
			y += rowH;
		}
	};
	placeRows(0, statRows);

	const bool hasLifeSection = !lifeRows.empty() || !flavorText.empty();
	if (hasLifeSection)
	{
		y += kInfoGapAroundSeparator;
		m_infoSepLife->setPosition(kInfoTextPadding, std::floor(y));
		m_infoSepLife->setSize(kInfoContentWidth, kInfoSeparatorHeight);
		m_infoSepLife->setVisible(true);
		y += kInfoSeparatorHeight + kInfoGapAroundSeparator;

		placeRows(statRows.size(), lifeRows);

		if (!flavorText.empty())
		{
			if (!lifeRows.empty())
				y += kInfoGapBeforeFlavor;
			m_infoFlavorLabel->setPosition(kInfoTextPadding, y);
			m_infoFlavorLabel->setVisible(true);
			y += m_infoFlavorLabel->getSize().y;
		}
		else
		{
			m_infoFlavorLabel->setVisible(false);
		}
	}
	else
	{
		m_infoSepLife->setVisible(false);
		m_infoFlavorLabel->setVisible(false);
	}

	const float clientHeight = std::ceil(y + kInfoTextPadding);
	const sf::Vector2f desiredClientSize(kInfoClientWidth, clientHeight);

	// Only resize/re-anchor when the client size changes, so dragging the window
	// stays possible during live value updates (width never changes).
	const sf::Vector2f currentClientSize = m_infoWindow->getClientSize();
	if (std::abs(currentClientSize.x - desiredClientSize.x) > 0.01f ||
		std::abs(currentClientSize.y - desiredClientSize.y) > 0.01f)
	{
		const sf::Vector2f oldPos = m_infoWindow->getPosition();
		const sf::Vector2f oldAbsPos = m_infoWindow->getAbsolutePosition();
		const float oldBottom = oldAbsPos.y + m_infoWindow->getSize().y;

		bool atDefaultAnchor = !m_infoLaidOut;
		if (!atDefaultAnchor && m_infoWindow->getParent())
		{
			const sf::Vector2f parentSize = m_infoWindow->getParent()->getSize();
			atDefaultAnchor = std::abs(oldAbsPos.x - 5.0f) < 0.5f &&
				std::abs(oldBottom - (parentSize.y - kInfoBottomMargin)) < 0.5f;
		}

		m_infoWindow->setClientSize(tgui::Vector2f(desiredClientSize.x, desiredClientSize.y));

		if (atDefaultAnchor)
		{
			// Anchor bottom-left above the event ticker; the layout expression keeps it pinned on window resize.
			const int bottomOffset = static_cast<int>(std::lround(kInfoBottomMargin + m_infoWindow->getSize().y));
			const std::string yExpr = "100% - " + std::to_string(bottomOffset);
			m_infoWindow->setPosition(5.0f, tgui::Layout(tgui::String(yExpr)));
		}
		else
		{
			// Dragged window: preserve the user's x and bottom edge so height changes
			// expand upward instead of jumping horizontally.
			const float newY = oldBottom - m_infoWindow->getSize().y;
			m_infoWindow->setPosition(oldPos.x, newY);
		}
		m_infoLaidOut = true;
	}
	m_infoWindow->setVisible(true);
}

void ObjectInfo::render(Space& space, sf::RenderWindow& window)
{
	Planet* target = space.findPlanetPtr(target_id);
	if (!target)
	{
		deactivate();
		return;
	}

	set_visible(space.editPanelOpen);
	update_info_text();
	update_ui_values(space, window);
	
	sf::Vector2f pos(target->getx(), target->gety());
	
	sf::Vertex v[] =
	{
		sf::Vertex(sf::Vector2f(pos.x + 400 * target->getxv(), pos.y + 400 * target->getyv()),sf::Color::Red),
		sf::Vertex(pos, sf::Color::Red)
	};
	window.draw(v, 2, sf::Lines);
	
	if (space.get_iteration() % TRAILFREQ == 0)
		space.addTrail(pos, TRAILLIFE);

	// When the Life Drawing layer is active it already draws all life visuals;
	// otherwise show them for the selected body only.
	if (!space.config.layer_life)
	{
		space.drawLifeVisuals(window, *target);
		space.drawCivConnections(window, *target, true);
	}

	Planet* target_parent = space.findPlanetPtr(m_partner.get());
	if (target_parent)
	{
		sf::Vertex g[] =
		{
			sf::Vertex(sf::Vector2f(target_parent->getx(), target_parent->gety()),sf::Color(255, 255, 0, 80)),
			sf::Vertex(sf::Vector2f(pos.x, pos.y), sf::Color(255, 255, 0, 80))
		};
		window.draw(g, 2, sf::Lines);

		//CENTER OF MASS
		sf::CircleShape middle(2);
		middle.setOrigin(2, 2);
		middle.setFillColor(sf::Color(255, 255, 0, 150));

		double dist = std::hypot(target_parent->getx() - pos.x, 
									target_parent->gety() - pos.y);

		dist *= (target_parent->getMass()) / (target->getMass() + target_parent->getMass());
		double angleb = atan2(target_parent->gety() - target->gety(), target_parent->getx() - target->getx());

		middle.setPosition(target->getx() + dist * cos(angleb),
			target->gety() + dist * sin(angleb));
		window.draw(middle);
	}

	// Thin connector line from the closest corner of the Object Info window to
	// the selected body. Drawn in pixel space under the TGUI window (gui.draw
	// happens later), so the window itself naturally occludes the line if needed.
	if (m_infoWindow && m_infoWindow->isVisible())
	{
		const sf::Vector2f winPos = m_infoWindow->getAbsolutePosition();
		const sf::Vector2f winSize = m_infoWindow->getSize();
		const sf::Vector2i objectPx = window.mapCoordsToPixel(sf::Vector2f(target->getx(), target->gety()), window.getView());
		const sf::Vector2f objectScreen(static_cast<float>(objectPx.x), static_cast<float>(objectPx.y));

		const sf::Vector2f corners[4] = {
			winPos,
			{ winPos.x + winSize.x, winPos.y },
			{ winPos.x, winPos.y + winSize.y },
			{ winPos.x + winSize.x, winPos.y + winSize.y }
		};
		sf::Vector2f closest = corners[0];
		float bestDistSq = std::numeric_limits<float>::max();
		for (const auto& corner : corners)
		{
			const sf::Vector2f d = corner - objectScreen;
			const float distSq = d.x * d.x + d.y * d.y;
			if (distSq < bestDistSq)
			{
				bestDistSq = distSq;
				closest = corner;
			}
		}

		const sf::Color lineColor(0, 255, 255, 105); // faint cyan
		sf::VertexArray line(sf::PrimitiveType::Lines, 2);
		line[0] = sf::Vertex(closest, lineColor);
		line[1] = sf::Vertex(objectScreen, lineColor);

		// Use an explicit pixel-space view sized to the current window so the line
		// stays accurate after the window has been resized (default view can be stale).
		const sf::View previousView = window.getView();
		const sf::Vector2u windowSize = window.getSize();
		window.setView(sf::View(sf::FloatRect(0.0f, 0.0f, static_cast<float>(windowSize.x), static_cast<float>(windowSize.y))));
		window.draw(line);
		window.setView(previousView);
	}
}