// Widgets, hotkeys and on-screen texts of Space.
#include "space.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include "console.h"
#include "diagnostics.h"
#include "diagnostics_ui.h"
#include "input.h"
#include "space_persistence.h"
#include "StringConstants.h"
#include "user_functions.h"

namespace {
// Standardize a bottom-right icon button: 25x25 hitbox and 32x32 source art
// scaled exactly to fill the button (TGUI adds a 1px border inset by default,
// which would shrink the glyph). Chrome stays transparent apart from hover.
void setupBottomRightIconButton(tgui::BitmapButton::Ptr& button, sf::Texture& texture,
	sf::RenderTexture& rt)
{
	rt.display();
	texture = rt.getTexture();

	tgui::Texture image;
	const sf::Image pixels = texture.copyToImage();
	image.loadFromPixelData(pixels.getSize(), pixels.getPixelsPtr());

	button->setSize(25, 25);
	button->setImage(image);
	button->getRenderer()->setBorders(0);
	button->getRenderer()->setBackgroundColor(sf::Color::Transparent);
	button->getRenderer()->setBorderColor(sf::Color::Transparent);
	button->getRenderer()->setBackgroundColorHover(sf::Color(255, 255, 255, 50));
	button->setImageScaling(1.0f);
}
}

void Space::refreshOptionLabels()
{
	{
		std::stringstream ss;
		ss << std::fixed << std::setprecision(1) << config.fuel_burn_rate;
		fuelBurnLabel->setText("Fuel burn: " + ss.str() + "x");
	}
	autoBoundSizeLabel->setText("Auto bound size: " + std::to_string(config.autobound_size));
	{
		std::stringstream ss;
		ss << "Layer density: " << config.viz_density << "%";
		vizDensityLabel->setText(ss.str());
	}
	{
		std::stringstream ss;
		ss << "Predictor bodies: " << config.predictor_max_bodies;
		predBodiesLabel->setText(ss.str());
	}
	{
		std::stringstream ss;
		ss << "Predictor mass ratio: " << static_cast<int>(std::lround(config.predictor_mass_ratio * 100.0)) << "%";
		predMassRatioLabel->setText(ss.str());
	}
	{
		std::stringstream ss;
		ss << std::fixed << std::setprecision(1) << "Predictor corridor: " << config.predictor_corridor_factor << "x";
		predCorridorLabel->setText(ss.str());
	}
	maxParticlesLabel->setText("Max particles: " + std::to_string(config.max_particles));
}

void Space::syncConfigToWidgets()
{
	const bool prev_suppress = suppress_option_save;
	suppress_option_save = true;
	gravityCheckBox->setChecked(config.gravity_enabled);
	heatCheckBox->setChecked(config.heat_enabled);
	bloomCheckBox->setChecked(config.bloom_enabled);
	gravityLayerCheckBox->setChecked(config.layer_gravity);
	temperatureLayerCheckBox->setChecked(config.layer_temperature);
	gravityVectorsLayerCheckBox->setChecked(config.layer_gravity_vectors);
	lifeLayerCheckBox->setChecked(config.layer_life);
	vizDensitySlider->setValue(static_cast<float>(config.viz_density));
	trailsLayerCheckBox->setChecked(config.layer_trails);
	habitabilityLayerCheckBox->setChecked(config.layer_habitability);
	orbitLayerCheckBox->setChecked(config.layer_orbit);
	rocheLayerCheckBox->setChecked(config.layer_roche);
	lagrangeLayerCheckBox->setChecked(config.layer_lagrange);
	autoBound->setChecked(config.autobound);
	autoBoundSizeSlider->setValue(static_cast<float>(config.autobound_size));
	timeStepSlider->setValue(config.timestep_slider_value);
	fuelBurnSlider->setValue(static_cast<float>(config.fuel_burn_rate * 10.0));
	predBodiesSlider->setValue(static_cast<float>(config.predictor_max_bodies));
	predMassRatioSlider->setValue(static_cast<float>(config.predictor_mass_ratio * 100.0));
	predCorridorSlider->setValue(static_cast<float>(config.predictor_corridor_factor * 10.0));
	maxParticlesSlider->setValue(static_cast<float>(config.max_particles));
	temperatureUnitSelector->select(static_cast<size_t>(std::clamp(config.temperature_unit, 0, 2)));
	refreshOptionLabels();
	system_insight.set_open(config.system_insight);
	suppress_option_save = prev_suppress;
	// Apply the console preference immediately (covers startup, checkbox,
	// UDP SET show_console and loadState sync).
	console::apply(config.show_console);
}

void Space::hotkeys(sf::Event event, sf::View & view, const sf::RenderWindow& window)
{
	if (event.type == sf::Event::KeyReleased && event.key.code == sf::Keyboard::RControl)
	{
		ship.switchTool(*this);
		return;
	}

	const bool is_key = event.type == sf::Event::KeyPressed || event.type == sf::Event::KeyReleased;
	if (is_key ? event.key.control : input::wasKeyDown(sf::Keyboard::LControl) || input::wasKeyDown(sf::Keyboard::RControl))
	{
		return;
	}

	if (input::wasKeyDown(sf::Keyboard::Comma) && timeStepSlider->getValue() > timeStepSlider->getMinimum())
		timeStepSlider->setValue(std::max(timeStepSlider->getValue() - 1, timeStepSlider->getMinimum()));

	if (input::wasKeyDown(sf::Keyboard::Period) && timeStepSlider->getValue() < timeStepSlider->getMaximum())
		timeStepSlider->setValue(std::min(timeStepSlider->getValue() + 1, timeStepSlider->getMaximum()));

	setFunctionGUIFromHotkeys(functions, event);

	if (event.type == sf::Event::KeyReleased)
	{
		switch (event.key.code)
		{
		case sf::Keyboard::P:
			config.paused = !config.paused;
			break;
		case sf::Keyboard::Escape:
			if (quitDialog->isVisible()) {
				diag::flush();
				exit(0);
			}
			else
				quitDialog->setVisible(true);
			break;
		case sf::Keyboard::R:
			full_reset(view, window);
			break;
		case sf::Keyboard::F1:
			config.show_gui = !config.show_gui;
			break;
		case sf::Keyboard::F2:
			config.layer_gravity = !config.layer_gravity;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F3:
			config.layer_temperature = !config.layer_temperature;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F4:
			config.layer_life = !config.layer_life;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F6:
			config.layer_gravity_vectors = !config.layer_gravity_vectors;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F8:
			config.layer_trails = !config.layer_trails;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F9:
			config.system_insight = !config.system_insight;
			syncConfigToWidgets();
			break;
		case sf::Keyboard::F10:
			config.layer_habitability = !config.layer_habitability;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F11:
			config.layer_lagrange = !config.layer_lagrange;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F12:
			config.layer_orbit = !config.layer_orbit;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F5:
		{
			const std::string path = saveStatePath().string();
			const bool ok = saveStateToFile(path, &view);
			saveStateInfo->setText(ok ? "State saved" : "Save failed");
			if (ok)
				diag::info("Save", "State saved", path);
			else
				diag::error("Save", "Could not save state", path);
			break;
		}
		case sf::Keyboard::F7:
		{
			std::string err;
			const std::string path = saveStatePath().string();
			const bool ok = loadStateFromFile(path, &view, err);
			saveStateInfo->setText(ok ? "State loaded" : "Load failed");
			if (ok)
				diag::info("Load", "State loaded", path);
			else
				diag::error("Load", "Could not load state", err.empty() ? path : err);
			break;
		}
		}
	}
}

std::string Space::temperature_info_string(double temperature_kelvin, TemperatureUnit unit)
{
	switch (unit)
	{
	case TemperatureUnit::KELVIN:
		return std::to_string(static_cast<int>(temperature_kelvin)) + "K";
	case TemperatureUnit::CELSIUS:
		return std::to_string(static_cast<int>(temperature_kelvin - 273.15)) + "°C";
	case TemperatureUnit::FAHRENHEIT:
		return std::to_string(static_cast<int>((temperature_kelvin - 273.15) * 1.8 + 32.0)) + "°F";
	default:
		return "-";
	}
}

void Space::updateInfoBox()
{
	std::ostringstream zoomStr;
	zoomStr << std::fixed << std::setprecision(1) << (1.0 / click_and_drag_handler.get_zoom());

	simInfo->setText("Frame rate: " + std::to_string(fps) +
		"\nTotal mass: " + std::to_string(static_cast<int>(total_mass)) +
		"\nObjects: " + std::to_string(planets.size()) +
		"\nParticles: " + std::to_string(particles->size()) +
		"\nZoom: " + zoomStr.str());

	pausedInfo->setVisible(config.paused);
	saveScenarioButton->setEnabled(!planets.empty());

	// Event ticker: age events, fade out over ~30s, show newest 3.
	for (auto& e : life_events) ++e.frames;
	while (!life_events.empty() && life_events.back().frames > 2400) life_events.pop_back();
	for (int i = 0; i < 3; ++i) {
		auto& lbl = eventLabels[i];
		if (static_cast<size_t>(i) < life_events.size()) {
			const auto& ev = life_events[i];
			if (event_shown[i] != ev.text) {
				event_shown[i] = ev.text;
				lbl->setText(ev.text);
			}
			const int alpha = ev.frames < 1500 ? 255
				: std::max(0, 255 - (ev.frames - 1500) * 255 / 900);
			lbl->getRenderer()->setTextColor(sf::Color(ev.color.r, ev.color.g, ev.color.b,
				static_cast<sf::Uint8>(alpha)));
			lbl->setVisible(true);
		} else {
			if (!event_shown[i].empty()) {
				event_shown[i].clear();
				lbl->setText("");
			}
			lbl->setVisible(false);
		}
	}

	if (ship.isExist())
	{
		toolInfo->setVisible(true);
		toolInfo->setText("Tool: " + ship.getToolName() + " (R-Ctrl to switch)");
	}
	else
	{
		toolInfo->setVisible(false);
	}
}

void Space::initSetup()
{
	simInfo->getVerticalScrollbar()->setPolicy(tgui::Scrollbar::Policy::Never);
	simInfo->setSize(140, 60);
	simInfo->setPosition(5, 5);
	simInfo->setTextSize(13);

	// Bottom-center ship tool description (keeps it clear of the bottom-left event ticker).
	toolInfo->setOrigin({ 0.5f, 1.0f });
	toolInfo->setPosition("50%", "100% - 10");
	toolInfo->setTextSize(18);
	toolInfo->getRenderer()->setTextColor(sf::Color::White);
	toolInfo->setText("Tool: Energy cannon (R-Ctrl to switch)");

	saveStateInfo->setPosition("100% - 101", "100% - 56");
	saveStateInfo->setSize(130, 18);
	saveStateInfo->setTextSize(12);
	saveStateInfo->getRenderer()->setTextColor(sf::Color::Red);
	saveStateInfo->setText("");

	pausedInfo->setSize(70, 18);
	pausedInfo->setTextSize(12);
	pausedInfo->getRenderer()->setTextColor(sf::Color::Red);
	pausedInfo->setText("PAUSED");
	pausedInfo->setVisible(false);

	for (int i = 0; i < 3; ++i) {
		auto& lbl = eventLabels[i];
		if (i == 0) lbl->setPosition(5, "100% - 28");
		else if (i == 1) lbl->setPosition(5, "100% - 46");
		else lbl->setPosition(5, "100% - 64");
		lbl->setSize(460, 18);
		lbl->setTextSize(13);
		lbl->getRenderer()->setBackgroundColor(sf::Color(0, 0, 0, 110));
		lbl->setText("");
	}

	functions->setItemHeight(14);
	functions->getScrollbar()->setPolicy(tgui::Scrollbar::Policy::Never);
	functions->setTextSize(13);
	functions->setPosition(5, tgui::bindBottom(simInfo) + 2 * UI_SEPERATION_DISTANCE);

	fillFunctionGUIDropdown(functions);
	
	functions->setSize(140, functions->getItemCount()*functions->getItemHeight()+5);

	// Procedurally generate a pencil icon for edit button. Shared 32x32 art
	// canvas: every icon spans a centered ~24x24 ink box ([4,28] on both axes)
	// so all three buttons read as the same visual size after 32 -> 25 scaling.
	{
		sf::RenderTexture ert;
		ert.create(32, 32);
		ert.clear(sf::Color::Transparent);

		// Solid diagonal pencil (body + tip) centered on (16,16). Rotated -45
		// degrees, its axis-aligned bounding box is ~24x24, matching the cog
		// and table icons.
		sf::ConvexShape pencil;
		pencil.setPointCount(5);
		constexpr float halfLen = 14.75f;
		constexpr float halfW = 4.5f;
		constexpr float tipLen = 8.0f;
		pencil.setPoint(0, { -halfLen, -halfW });
		pencil.setPoint(1, { halfLen - tipLen, -halfW });
		pencil.setPoint(2, { halfLen, 0.0f });
		pencil.setPoint(3, { halfLen - tipLen, halfW });
		pencil.setPoint(4, { -halfLen, halfW });
		// The pointed tip has no width, so the rotated bounding box is offset
		// from the shape origin; nudge it so the ~24x24 ink box stays centered
		// on (16,16) like the cog and table icons.
		constexpr float kR = 0.70710678f;
		pencil.setPosition(16.0f + halfW * 0.5f * kR, 16.0f - halfW * 0.5f * kR);
		pencil.setRotation(-45);
		pencil.setFillColor(sf::Color(200, 200, 200));
		ert.draw(pencil);

		setupBottomRightIconButton(editObjectButton, editButtonTexture, ert);
		editObjectButton->setPosition("100% - 68", "100% - 33");
		editObjectButton->setVisible(false);
		editObjectButton->onPress([this]() { editPanelOpen = !editPanelOpen; });
	}

	newPlanetInfo->getVerticalScrollbar()->setPolicy(tgui::Scrollbar::Policy::Never);
	newPlanetInfo->setSize(140, 32);
	newPlanetInfo->setPosition(5, tgui::bindBottom(functions) + 2 * UI_SEPERATION_DISTANCE);
	newPlanetInfo->setTextSize(14);

	objectTypeSelector->addItem(StringConstants::PLANET_ROCKY);
	objectTypeSelector->addItem(StringConstants::PLANET_TERRESTRIAL);
	objectTypeSelector->addItem(StringConstants::PLANET_GAS_GIANT);
	objectTypeSelector->addItem(StringConstants::PLANET_BROWN_DWARF);
	objectTypeSelector->addItem(StringConstants::PLANET_STAR);
	objectTypeSelector->setSelectedItem(StringConstants::PLANET_ROCKY);
	objectTypeSelector->setPosition(5, tgui::bindBottom(newPlanetInfo) + UI_SEPERATION_DISTANCE);
	objectTypeSelector->setSize(140, 20);
	objectTypeSelector->setVisible(true);

	objectTypeSelector->onItemSelect([this](const tgui::String& item) {
		if (item == "Rocky") {
			massSlider->setMinimum(1);
			massSlider->setMaximum(ROCKYLIMIT - 1);
		}
		else if (item == "Terrestrial") {
			massSlider->setMinimum(ROCKYLIMIT);
			massSlider->setMaximum(TERRESTRIALLIMIT - 1);
		}
		else if (item == "Gas Giant") {
			massSlider->setMinimum(TERRESTRIALLIMIT);
			massSlider->setMaximum(BROWNDWARFLIMIT - 1);
		}
		else if (item == "Brown Dwarf") {
			massSlider->setMinimum(BROWNDWARFLIMIT);
			massSlider->setMaximum(GASGIANTLIMIT - 1);
		}
		else if (item == "Star") {
			massSlider->setMinimum(GASGIANTLIMIT);
			massSlider->setMaximum(STARLIMIT - 1);
		}
		massSlider->setValue(massSlider->getMinimum());
	});


	massSlider->setPosition(5, tgui::bindBottom(objectTypeSelector) + UI_SEPERATION_DISTANCE);
	massSlider->setSize(140, 10);
	massSlider->setValue(1);
	massSlider->setMinimum(1);
	massSlider->setMaximum(ROCKYLIMIT - 1);


	timeStepLabel->setText("Timestep");
	timeStepLabel->setTextSize(14);
	timeStepLabel->getRenderer()->setTextColor(sf::Color::White);
	timeStepLabel->setPosition("100% - 250", 5);

	timeStepSlider->setPosition(tgui::bindRight(timeStepLabel) + 10, 8);
	timeStepSlider->setSize(160, 10);
	timeStepSlider->setValue(TIMESTEP_VALUE_START);
	timeStepSlider->setMinimum(0);
	timeStepSlider->setMaximum(MAX_TIMESTEP);

	// Keep the PAUSED indicator beside the timestep controls (left of the "Timestep" label).
	pausedInfo->setPosition(tgui::bindLeft(timeStepLabel) - 80, 5);

	temperatureUnitSelector->add("K");
	temperatureUnitSelector->add("°C");
	temperatureUnitSelector->add("°F");
	temperatureUnitSelector->select(static_cast<size_t>(std::clamp(config.temperature_unit, 0, 2)));
	temperatureUnitSelector->onTabSelect([this](const tgui::String&) {
		config.temperature_unit = std::clamp(temperatureUnitSelector->getSelectedIndex(), 0, 2);
		saveOptions();
	});
	temperatureUnitSelector->setTextSize(10);
	temperatureUnitSelector->setTabHeight(12);

	// Procedurally generate a cog icon centered on (16,16) with outer radius
	// ~12 px (teeth reach [4,28] on both axes, matching the other icons).
	{
		sf::RenderTexture rt;
		rt.create(32, 32);
		rt.clear(sf::Color::Transparent);

		sf::CircleShape body(8.5f);
		body.setOrigin(8.5f, 8.5f);
		body.setPosition(16, 16);
		body.setFillColor(sf::Color(200, 200, 200));
		rt.draw(body);

		sf::RectangleShape tooth(sf::Vector2f(4.5f, 4.5f));
		tooth.setOrigin(2.25f, 11.8f);
		tooth.setPosition(16, 16);
		tooth.setFillColor(sf::Color(200, 200, 200));

		for (int i = 0; i < 8; ++i)
		{
			tooth.setRotation(i * 45.0f);
			rt.draw(tooth);
		}

		sf::CircleShape hole(3.2f);
		hole.setOrigin(3.2f, 3.2f);
		hole.setPosition(16, 16);
		hole.setFillColor(sf::Color::Transparent);
		// Use blend mode to cut a hole
		rt.draw(hole, sf::BlendNone);

		setupBottomRightIconButton(optionsButton, optionsButtonTexture, rt);
		optionsButton->setPosition("100% - 35", "100% - 33");
		optionsButton->onPress([this]() { optionsMenu->setVisible(!optionsMenu->isVisible()); });
	}

	// Procedurally generate a table/list icon for the System Insight toggle.
	// Rows span x 4..28 and y 4..28, centered on (16,16) like the other icons.
	{
		sf::RenderTexture irt;
		irt.create(32, 32);
		irt.clear(sf::Color::Transparent);
		for (int row = 0; row < 3; ++row)
		{
			const float y = 4.0f + row * 9.5f;
			sf::RectangleShape dot(sf::Vector2f(5, 5));
			dot.setPosition(4, y);
			dot.setFillColor(sf::Color(200, 200, 200));
			irt.draw(dot);

			sf::RectangleShape bar(sf::Vector2f(16, 5));
			bar.setPosition(12, y);
			bar.setFillColor(sf::Color(200, 200, 200));
			irt.draw(bar);
		}
		setupBottomRightIconButton(insightButton, insightButtonTexture, irt);
		// Edit button starts hidden, so default to the compact 4-icon layout
		// (clear, scenarios, insight, options); runsim regroups when the edit pencil appears.
		insightButton->setPosition("100% - 68", "100% - 33");
		insightButton->onPress([this]() {
			config.system_insight = !config.system_insight;
			syncConfigToWidgets();
		});
	}

	// Procedurally generate a trash-can icon for the clear-scene/reset button.
	// Same 32x32 canvas / ~24x24 centered ink box as the other bottom-right icons.
	{
		sf::RenderTexture crt;
		crt.create(32, 32);
		crt.clear(sf::Color::Transparent);
		const sf::Color iconCol(200, 200, 200);

		sf::RectangleShape handle(sf::Vector2f(6.0f, 2.5f));
		handle.setPosition(13.0f, 4.5f);
		handle.setFillColor(iconCol);
		crt.draw(handle);

		sf::RectangleShape lid(sf::Vector2f(20.0f, 3.0f));
		lid.setPosition(6.0f, 7.0f);
		lid.setFillColor(iconCol);
		crt.draw(lid);

		sf::RectangleShape body(sf::Vector2f(14.0f, 16.5f));
		body.setPosition(9.0f, 11.5f);
		body.setFillColor(iconCol);
		crt.draw(body);

		for (int i = 0; i < 3; ++i)
		{
			sf::RectangleShape slot(sf::Vector2f(2.0f, 11.0f));
			slot.setPosition(11.5f + i * 3.5f, 14.0f);
			slot.setFillColor(sf::Color::Transparent);
			crt.draw(slot, sf::BlendNone);
		}

		setupBottomRightIconButton(clearButton, clearButtonTexture, crt);
		clearButton->setPosition("100% - 134", "100% - 33");
		clearButton->onPress([this]() { resetRequested = true; });
	}

	// A ringed planet for the scenario menu, about 24 px wide like the other icons.
	{
		sf::RenderTexture srt;
		srt.create(32, 32);
		srt.clear(sf::Color::Transparent);
		const sf::Color iconCol(200, 200, 200);

		sf::CircleShape ring(12.5f, 60);
		ring.setOrigin(12.5f, 12.5f);
		ring.setPosition(16, 16);
		ring.setScale(1.0f, 0.36f);
		ring.setRotation(-25);
		ring.setFillColor(sf::Color::Transparent);
		ring.setOutlineThickness(3.0f);
		ring.setOutlineColor(iconCol);
		srt.draw(ring);

		sf::CircleShape gap(9.0f, 40); // keeps the ring apart from the planet
		gap.setOrigin(9.0f, 9.0f);
		gap.setPosition(16, 16);
		gap.setFillColor(sf::Color::Transparent);
		srt.draw(gap, sf::BlendNone);

		sf::CircleShape planet(7.0f, 40);
		planet.setOrigin(7.0f, 7.0f);
		planet.setPosition(16, 16);
		planet.setFillColor(iconCol);
		srt.draw(planet);

		setupBottomRightIconButton(scenarioButton, scenarioButtonTexture, srt);
		scenarioButton->setPosition("100% - 101", "100% - 33");
	}
	setupScenarioMenu();

	// Two-column options menu: simulation settings on the left, overlay layers,
	// visualization density and predictor tuning on the right.
	constexpr float kMenuW = 380.0f;
	constexpr float kMenuH = 438.0f;
	constexpr float kLeftX = 12.0f;
	constexpr float kRightX = 196.0f;
	constexpr float kControlW = 160.0f;

	optionsMenu->setSize(kMenuW, kMenuH);
	optionsMenu->setPosition("50% - 190", "50% - 219");
	optionsMenu->setVisible(false);
	optionsMenu->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);

	gravityCheckBox->setPosition(kLeftX, 8);
	gravityCheckBox->setChecked(config.gravity_enabled);
	gravityCheckBox->onChange([this](bool checked) { config.gravity_enabled = checked; saveOptions(); });
	optionsMenu->add(gravityCheckBox);

	heatCheckBox->setPosition(kLeftX, 34);
	heatCheckBox->setChecked(config.heat_enabled);
	heatCheckBox->onChange([this](bool checked) { config.heat_enabled = checked; saveOptions(); });
	optionsMenu->add(heatCheckBox);

	bloomCheckBox->setPosition(kLeftX, 60);
	bloomCheckBox->setChecked(config.bloom_enabled);
	bloomCheckBox->onChange([this](bool checked) { config.bloom_enabled = checked; saveOptions(); });
	bloomCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(bloomCheckBox);

	autoBound->setPosition(kLeftX, 86);
	autoBound->setChecked(config.autobound);
	autoBound->onCheck([this]() { config.autobound = true; saveOptions(); });
	autoBound->onUncheck([this]() { config.autobound = false; bound.setActiveState(false); saveOptions(); });
	autoBound->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(autoBound);

	autoBoundSizeLabel->setPosition(kLeftX, 112);
	autoBoundSizeLabel->setTextSize(12);
	autoBoundSizeLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(autoBoundSizeLabel);

	autoBoundSizeSlider->setPosition(kLeftX, 130);
	autoBoundSizeSlider->setSize(kControlW, 16);
	autoBoundSizeSlider->setMinimum(AUTOBOUND_SIZE_MIN);
	autoBoundSizeSlider->setMaximum(AUTOBOUND_SIZE_MAX);
	autoBoundSizeSlider->setStep(AUTOBOUND_SIZE_STEP);
	autoBoundSizeSlider->setValue(static_cast<float>(config.autobound_size));
	autoBoundSizeSlider->onValueChange([this](float value) {
		config.autobound_size = autoboundSize(value);
		// The ring of a running Auto Bound follows at once, also while paused.
		if (config.autobound && bound.isActive())
			bound.setRad(config.autobound_size);
		refreshOptionLabels();
		saveOptions();
	});
	optionsMenu->add(autoBoundSizeSlider);

	fuelBurnLabel->setPosition(kLeftX, 160);
	fuelBurnLabel->setTextSize(12);
	fuelBurnLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(fuelBurnLabel);

	fuelBurnSlider->setPosition(kLeftX, 178);
	fuelBurnSlider->setSize(kControlW, 16);
	fuelBurnSlider->setMinimum(0);
	fuelBurnSlider->setMaximum(static_cast<float>(FUEL_BURN_MAX * 10.0));
	fuelBurnSlider->setValue(static_cast<float>(config.fuel_burn_rate * 10.0));
	fuelBurnSlider->onValueChange([this](float value) {
		config.fuel_burn_rate = value / 10.0;
		refreshOptionLabels();
		saveOptions();
	});
	optionsMenu->add(fuelBurnSlider);

	temperatureUnitLabel->setText("Temperature unit:");
	temperatureUnitLabel->setPosition(kLeftX, 202);
	temperatureUnitLabel->setTextSize(12);
	temperatureUnitLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(temperatureUnitLabel);

	temperatureUnitSelector->setPosition(kLeftX, 220);
	optionsMenu->add(temperatureUnitSelector);

	maxParticlesLabel->setPosition(kLeftX, 248);
	maxParticlesLabel->setTextSize(12);
	maxParticlesLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(maxParticlesLabel);

	maxParticlesSlider->setPosition(kLeftX, 266);
	maxParticlesSlider->setSize(kControlW, 16);
	maxParticlesSlider->setMinimum(MAX_PARTICLES_MIN);
	maxParticlesSlider->setMaximum(MAX_PARTICLES_MAX);
	maxParticlesSlider->setValue(static_cast<float>(config.max_particles));
	maxParticlesSlider->onValueChange([this](float value) {
		config.max_particles = std::clamp(static_cast<int>(std::lround(value)),
			MAX_PARTICLES_MIN, MAX_PARTICLES_MAX);
		refreshOptionLabels();
		saveOptions();
	});
	optionsMenu->add(maxParticlesSlider);

	// Opens the Diagnostics log window (the "Show console window" toggle lives
	// inside that window rather than in the Options menu).
	diagnosticsButton->setPosition(kLeftX, 296);
	diagnosticsButton->setSize(kControlW, 24);
	diagnosticsButton->setTextSize(12);
	diagnosticsButton->onPress([this]() {
		if (diagnostics_ui)
			diagnostics_ui->openWindow();
	});
	optionsMenu->add(diagnosticsButton);

	// Visualization layers (see visualization.h). F2/F3/F4/F6/F8/F10/F11/F12 toggle them too.
	gravityLayerCheckBox->setPosition(kRightX, 8);
	gravityLayerCheckBox->setChecked(config.layer_gravity);
	gravityLayerCheckBox->onChange([this](bool checked) { config.layer_gravity = checked; saveOptions(); });
	gravityLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(gravityLayerCheckBox);

	temperatureLayerCheckBox->setPosition(kRightX, 34);
	temperatureLayerCheckBox->setChecked(config.layer_temperature);
	temperatureLayerCheckBox->onChange([this](bool checked) { config.layer_temperature = checked; saveOptions(); });
	temperatureLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(temperatureLayerCheckBox);

	gravityVectorsLayerCheckBox->setPosition(kRightX, 60);
	gravityVectorsLayerCheckBox->setChecked(config.layer_gravity_vectors);
	gravityVectorsLayerCheckBox->onChange([this](bool checked) { config.layer_gravity_vectors = checked; saveOptions(); });
	gravityVectorsLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(gravityVectorsLayerCheckBox);

	lifeLayerCheckBox->setPosition(kRightX, 86);
	lifeLayerCheckBox->setChecked(config.layer_life);
	lifeLayerCheckBox->onChange([this](bool checked) { config.layer_life = checked; saveOptions(); });
	lifeLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(lifeLayerCheckBox);

	trailsLayerCheckBox->setPosition(kRightX, 112);
	trailsLayerCheckBox->setChecked(config.layer_trails);
	trailsLayerCheckBox->onChange([this](bool checked) { config.layer_trails = checked; saveOptions(); });
	trailsLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(trailsLayerCheckBox);

	habitabilityLayerCheckBox->setPosition(kRightX, 138);
	habitabilityLayerCheckBox->setChecked(config.layer_habitability);
	habitabilityLayerCheckBox->onChange([this](bool checked) { config.layer_habitability = checked; saveOptions(); });
	habitabilityLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(habitabilityLayerCheckBox);

	orbitLayerCheckBox->setPosition(kRightX, 164);
	orbitLayerCheckBox->setChecked(config.layer_orbit);
	orbitLayerCheckBox->onChange([this](bool checked) { config.layer_orbit = checked; saveOptions(); });
	orbitLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(orbitLayerCheckBox);

	rocheLayerCheckBox->setPosition(kRightX, 190);
	rocheLayerCheckBox->setChecked(config.layer_roche);
	rocheLayerCheckBox->onChange([this](bool checked) { config.layer_roche = checked; saveOptions(); });
	rocheLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(rocheLayerCheckBox);

	lagrangeLayerCheckBox->setPosition(kRightX, 216);
	lagrangeLayerCheckBox->setChecked(config.layer_lagrange);
	lagrangeLayerCheckBox->onChange([this](bool checked) { config.layer_lagrange = checked; saveOptions(); });
	lagrangeLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(lagrangeLayerCheckBox);

	// Shared sampling density for spatial visualization layers (heatmaps etc.).
	vizDensityLabel->setPosition(kRightX, 243);
	vizDensityLabel->setTextSize(12);
	vizDensityLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(vizDensityLabel);

	vizDensitySlider->setPosition(kRightX, 260);
	vizDensitySlider->setSize(kControlW, 16);
	vizDensitySlider->setMinimum(VIZ_DENSITY_MIN);
	vizDensitySlider->setMaximum(VIZ_DENSITY_MAX);
	vizDensitySlider->setValue(static_cast<float>(config.viz_density));
	vizDensitySlider->onValueChange([this](float value) {
		config.viz_density = std::clamp(static_cast<int>(std::lround(value)),
			VIZ_DENSITY_MIN, VIZ_DENSITY_MAX);
		refreshOptionLabels();
		saveOptions();
	});
	optionsMenu->add(vizDensitySlider);

	predBodiesLabel->setPosition(kRightX, 286);
	predBodiesLabel->setTextSize(12);
	predBodiesLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(predBodiesLabel);

	predBodiesSlider->setPosition(kRightX, 303);
	predBodiesSlider->setSize(kControlW, 16);
	predBodiesSlider->setMinimum(1);
	predBodiesSlider->setMaximum(100);
	predBodiesSlider->setValue(static_cast<float>(config.predictor_max_bodies));
	predBodiesSlider->onValueChange([this](float value) {
		config.predictor_max_bodies = std::clamp(static_cast<int>(std::lround(value)), 1, 100);
		refreshOptionLabels();
		saveOptions();
	});
	optionsMenu->add(predBodiesSlider);

	predMassRatioLabel->setPosition(kRightX, 328);
	predMassRatioLabel->setTextSize(12);
	predMassRatioLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(predMassRatioLabel);

	predMassRatioSlider->setPosition(kRightX, 345);
	predMassRatioSlider->setSize(kControlW, 16);
	predMassRatioSlider->setMinimum(0);
	predMassRatioSlider->setMaximum(50);
	predMassRatioSlider->setValue(static_cast<float>(config.predictor_mass_ratio * 100.0));
	predMassRatioSlider->onValueChange([this](float value) {
		config.predictor_mass_ratio = std::clamp(static_cast<double>(value) / 100.0, 0.0, 0.5);
		refreshOptionLabels();
		saveOptions();
	});
	optionsMenu->add(predMassRatioSlider);

	predCorridorLabel->setPosition(kRightX, 370);
	predCorridorLabel->setTextSize(12);
	predCorridorLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(predCorridorLabel);

	predCorridorSlider->setPosition(kRightX, 387);
	predCorridorSlider->setSize(kControlW, 16);
	predCorridorSlider->setMinimum(0);
	predCorridorSlider->setMaximum(100);
	predCorridorSlider->setValue(static_cast<float>(config.predictor_corridor_factor * 10.0));
	predCorridorSlider->onValueChange([this](float value) {
		config.predictor_corridor_factor = std::clamp(static_cast<double>(value) / 10.0, 0.0, 10.0);
		refreshOptionLabels();
		saveOptions();
	});
	optionsMenu->add(predCorridorSlider);

	optionsMenu->setPosition("50% - 190", "50% - 219");
	optionsMenu->setSize(kMenuW, kMenuH);

	// Apply loaded/current config to every option widget (also refreshes labels).
	syncConfigToWidgets();

	// Quit confirmation dialog
	quitDialog->setSize(200, 80);
	quitDialog->setPosition("50% - 100", "50% - 40");
	quitDialog->setVisible(false);
	quitDialog->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);

	auto quitButton = tgui::Button::create("Quit");
	quitButton->setPosition(15, 10);
	quitButton->setSize(75, 30);
	quitButton->onPress([]() { diag::flush(); exit(0); });
	quitDialog->add(quitButton);

	auto cancelButton = tgui::Button::create("Cancel");
	cancelButton->setPosition(110, 10);
	cancelButton->setSize(75, 30);
	cancelButton->onPress([this]() { quitDialog->setVisible(false); });
	quitDialog->add(cancelButton);
}

double Space::convertStringToDouble(std::string string)
{
	double result = 0.0;

	std::stringstream convert;

	convert << string;

	convert >> result;

	return result;
}
