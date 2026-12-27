#include "object_info.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include "Space.h"
#include "diagnostics.h"
#include "roche_limit.h"
#include <iomanip>
#include <limits>
#include <sstream>

namespace
{
	constexpr float kInfoTextPadding = 6.0f;
	constexpr float kInfoMinContentWidth = 120.0f; // keeps the "Object Info" title bar readable
	constexpr float kInfoMaxContentWidth = 420.0f; // long flavour text wraps instead of widening the window
	constexpr float kInfoBottomMargin = 78.0f;     // clears the 3-row event ticker (top edge at 100% - 64)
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
	if (m_space) m_space->trail.clear();
	if (panel)
		panel->setVisible(false);
	if (m_infoWindow)
		m_infoWindow->setVisible(false);
}

void ObjectInfo::activate(int new_target_id)
{
	target_id = new_target_id;
	// Switching focus starts a fresh trail for the new object.
	if (m_space) m_space->trail.clear();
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
	gui.add(m_infoWindow);

	m_infoLabel = tgui::Label::create();
	m_infoLabel->setPosition(kInfoTextPadding, kInfoTextPadding);
	m_infoLabel->setAutoSize(true); // label size follows the text so the window can hug it
	m_infoLabel->setTextSize(13);
	m_infoLabel->getRenderer()->setTextColor(sf::Color::Black);
	m_infoWindow->add(m_infoLabel);

	panel = tgui::ChildWindow::create("Object Editor");
	panel->setPosition("100% - 230", 100);
	panel->setVisible(false);
	panel->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);
	panel->onClose([this]() { deactivate(); });
	gui.add(panel);

		float y = 5;
		float labelWidth = 65;
		float boxX = 70;
		float boxWidth = 120;
		float rowHeight = 24;

		auto addRow = [&](const std::string& labelText, tgui::EditBox::Ptr& box, bool numeric = true) {
			auto label = tgui::Label::create(labelText);
			label->setPosition(5, y + 2);
			label->setSize(labelWidth, 18);
			label->getRenderer()->setTextColor(sf::Color::Black);
			label->setTextSize(12);
			panel->add(label);

			box = tgui::EditBox::create();
			box->setPosition(boxX, y);
			box->setSize(boxWidth, 20);
			box->setTextSize(12);
			if (numeric)
				box->setInputValidator(tgui::EditBox::Validator::Float);
			panel->add(box);
			y += rowHeight;
		};

	addRow("Name:", nameBox, false);
	nameBox->onReturnKeyPress([this](const tgui::String& val) {
		if (m_space && target_id != -1) {
			if (auto* p = m_space->findPlanetPtr(target_id)) {
				p->setName(val.toStdString());
			}
		}
	});

	addRow("Mass:", massBox);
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

	addRow("Temp (K):", tempBox);
	tempBox->onReturnKeyPress([this](const tgui::String& val) {
		if (m_space && target_id != -1) {
			if (auto* p = m_space->findPlanetPtr(target_id)) {
				try {
					p->setTemp(std::stod(val.toStdString()));
				} catch (...) { diag::warn("Editor", "Invalid number ignored", "Temp"); }
			}
		}
	});

	addRow("Pos X:", xBox);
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

	addRow("Pos Y:", yBox);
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

	addRow("Vel X:", vxBox);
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

	addRow("Vel Y:", vyBox);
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

	addRow("Atmo:", atmoBox);
	atmoBox->onReturnKeyPress([this](const tgui::String& val) {
		if (m_space && target_id != -1) {
			if (auto* p = m_space->findPlanetPtr(target_id)) {
				try {
					p->setAtmosphere(std::stod(val.toStdString()));
				} catch (...) { diag::warn("Editor", "Invalid number ignored", "Atmo"); }
			}
		}
	});

	addRow("Atmo Pot:", atmoPotBox);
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
	panel->add(lifeLabel);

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
	panel->add(lifeLevelSelector);
	y += rowHeight;

	panel->setSize(200, y + 25);
}

bool ObjectInfo::is_focused(sf::RenderWindow& window) const
{
	if (!panel || !panel->isVisible()) return false;

	if (sf::Mouse::isButtonPressed(sf::Mouse::Left))
		m_lastInteractionClock.restart();

	if (nameBox && nameBox->isFocused()) return true;
	if (massBox && massBox->isFocused()) return true;
	if (tempBox && tempBox->isFocused()) return true;
	if (xBox && xBox->isFocused()) return true;
	if (yBox && yBox->isFocused()) return true;
	if (vxBox && vxBox->isFocused()) return true;
	if (vyBox && vyBox->isFocused()) return true;
	if (atmoBox && atmoBox->isFocused()) return true;
	if (atmoPotBox && atmoPotBox->isFocused()) return true;
	
	if (lifeLevelSelector) {
		if (lifeLevelSelector->isFocused()) return true;
		
		// Fallback: if isFocused() doesn't work well for ComboBox in this version of TGUI
		// we check if mouse is over it while the panel is visible.
		sf::Vector2i mousePos = sf::Mouse::getPosition(window);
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
	if (!m_infoLabel || !m_space || target_id == -1) return;

	Planet* target = m_space->findPlanetPtr(target_id);
	if (!target) return;

	const auto selected_temp_unit = static_cast<TemperatureUnit>(m_space->temperatureUnitSelector->getSelectedIndex());

	std::string info = target->getName() +
		"\nType: " + target->getDisplayName() +
		"\nRadius: " + std::to_string(static_cast<int>(target->getRadius())) +
		"\nMass: " + std::to_string(static_cast<int>(target->getMass())) +
		"\nSpeed: " + ([&]() { std::ostringstream s; s << std::fixed << std::setprecision(2) << std::hypot(target->getxv(), target->getyv()); return s.str(); })() +
		"\nTemperature: " + Space::temperature_info_string(target->getTemp(), selected_temp_unit);

	Planet* target_parent = m_space->findPlanetPtr(target->getStrongestAttractorId());
	if (target_parent)
		info += "\nDistance: " + std::to_string(static_cast<int>(std::hypot(target->getx() - target_parent->getx(),
			target->gety() - target_parent->gety())));

	if (target->hasFuel() || target->isFuelDepleted())
	{
		int pct = static_cast<int>(target->fuelFraction() * 100.0);
		info += "\nFuel: " + std::to_string(pct) + "%";
	}

	if (target->getType() == TERRESTRIAL)
	{
		info += "\n\nAtmo: " + std::to_string((int)target->getCurrentAtmosphere()) + " / " + std::to_string((int)target->getAtmospherePotensial()) + "kPa";
		if (target->getLife().getTypeEnum() == 0)
			info += "\n\n" + target->getFlavorTextLife();
	}

	if (target->getLife().getTypeEnum() != 0)
	{
		info += "\n\nBiomass: " + std::to_string((int)target->getLife().getBmass()) + "MT";
		info += "\n" + target->getLife().getTypeString() + "\n" + target->getFlavorTextLife();
	}

	// Measure the natural (unwrapped) text size, then wrap long lines at the max width.
	m_infoLabel->setMaximumTextWidth(0);
	m_infoLabel->setText(info);
	sf::Vector2f labelSize = m_infoLabel->getSize();
	if (labelSize.x > kInfoMaxContentWidth)
	{
		m_infoLabel->setMaximumTextWidth(kInfoMaxContentWidth);
		m_infoLabel->setText(info);
		labelSize = m_infoLabel->getSize();
	}

	// Compact client area: hug the label with a small padding; min width keeps the title bar usable.
	const float clientWidth = std::max(labelSize.x, kInfoMinContentWidth) + 2.0f * kInfoTextPadding;
	const float clientHeight = labelSize.y + 2.0f * kInfoTextPadding;
	const sf::Vector2f desiredClientSize(clientWidth, clientHeight);

	// Only resize/re-anchor when the content size changes, so dragging the window stays possible.
	const sf::Vector2f currentClientSize = m_infoWindow->getClientSize();
	if (std::abs(currentClientSize.x - desiredClientSize.x) > 0.01f ||
		std::abs(currentClientSize.y - desiredClientSize.y) > 0.01f)
	{
		m_infoWindow->setClientSize(tgui::Vector2f(desiredClientSize.x, desiredClientSize.y));
		// Anchor bottom-left above the event ticker; layout expression keeps it pinned on window resize.
		const int bottomOffset = static_cast<int>(std::lround(kInfoBottomMargin + m_infoWindow->getSize().y));
		const std::string yExpr = "100% - " + std::to_string(bottomOffset);
		m_infoWindow->setPosition(5.0f, tgui::Layout(tgui::String(yExpr)));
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

	// Restored green habitable-zone ("goldilocks") ring for emitters with a
	// meaningful thermal habitable zone (stars, brown dwarfs, white dwarfs,
	// neutron stars; black holes and worlds are excluded by the predicate).
	auto drawGoldilocksRing = [&window](const Planet& body)
	{
		if (!body.hasGoldilocksZone())
			return;
		const auto goldilock_info = body.getGoldilockInfo();
		const double inner = goldilock_info.min_rad;
		const double outer = goldilock_info.max_rad;
		if (!std::isfinite(inner) || !std::isfinite(outer) ||
			!(inner > 0.0) || !(outer > inner))
			return;
		const float minRad = static_cast<float>(inner);
		const float maxRad = static_cast<float>(outer);
		if (!std::isfinite(minRad) || !std::isfinite(maxRad) ||
			!(minRad > 0.0f) || !(maxRad > minRad))
			return;

		sf::CircleShape g(minRad);
		g.setPointCount(100);
		g.setPosition(sf::Vector2f(body.getx(), body.gety()));
		g.setOrigin(minRad, minRad);
		g.setOutlineThickness(maxRad - minRad);
		g.setFillColor(sf::Color(0, 0, 0, 0));
		g.setOutlineColor(sf::Color(0, 200, 0, goldi_strength));
		window.draw(g);
	};

	// When the Life Drawing layer is active it already draws all life visuals;
	// otherwise show them for the selected body only.
	if (!space.config.layer_life)
	{
		space.drawLifeVisuals(window, *target);
		space.drawCivConnections(window, *target, true);
	}

	drawGoldilocksRing(*target);

	Planet* target_parent = space.findPlanetPtr(target->getStrongestAttractorId());
	if (target_parent)
	{
		sf::Vertex g[] =
		{
			sf::Vertex(sf::Vector2f(target_parent->getx(), target_parent->gety()),sf::Color(255, 255, 0, 80)),
			sf::Vertex(sf::Vector2f(pos.x, pos.y), sf::Color(255, 255, 0, 80))
		};
		window.draw(g, 2, sf::Lines);

		double rocheRad = RocheLimit::calculateLimitRadius(target_parent->getRadius() + target->getRadius(), target_parent->isCompactRemnant());
		sf::CircleShape omr(rocheRad);
		omr.setPosition(sf::Vector2f(target_parent->getx(), target_parent->gety()));
		omr.setOrigin(rocheRad, rocheRad);
		omr.setFillColor(sf::Color(0, 0, 0, 0));
		omr.setOutlineColor(sf::Color(255, 140, 0, 80));
		window.draw(omr);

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

		drawGoldilocksRing(*target_parent);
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