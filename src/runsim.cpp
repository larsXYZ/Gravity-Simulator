#include "space.h"

#include "user_functions.h"
#include "udp_server.h"
#include "visualization.h"
#include "diagnostics.h"
#include "input.h"
#include "rng.h"
#include "test_mode.h"
#include "diagnostics_ui.h"
#include "console.h"
#include <memory>
#include <SFML/OpenGL.hpp>

#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D // missing in the gl.h of Windows
#endif

// The right button held on the view this far from where it was pressed, in pixels, stops following.
static constexpr float FOLLOW_DETACH_DISTANCE = 3.f;

// A clicked button or list would go on using the keys that steer the ship.
static void releaseKeyboard(tgui::Gui& gui)
{
	const tgui::Widget::Ptr widget = gui.getFocusedLeaf();
	if (!widget)
		return;
	const bool is_button = std::dynamic_pointer_cast<tgui::ButtonBase>(widget) || std::dynamic_pointer_cast<tgui::RadioButton>(widget);
	const bool is_list = std::dynamic_pointer_cast<tgui::ListBox>(widget)
		&& widget->getWidgetName() != "#TGUI_INTERNAL$ComboBoxListBox#"; // an open dropdown
	if (is_button || is_list)
		widget->setFocused(false);
}

// With the panels hidden (F1) only a warning is still drawn, by DiagnosticsUi::drawFallback.
static tgui::Widget::Ptr frontPanelAt(const tgui::Gui& gui, bool panels_shown, float x, float y)
{
	const auto& widgets = gui.getWidgets(); // the front one is last
	for (auto it = widgets.rbegin(); it != widgets.rend(); ++it)
		if ((*it)->isVisible() && (panels_shown || (*it)->getWidgetName() == "toast") && (*it)->isMouseOnWidget({ x, y }))
			return *it;
	return nullptr;
}

static bool isOnPanel(const tgui::Gui& gui, bool panels_shown, float x, float y)
{
	return frontPanelAt(gui, panels_shown, x, y) != nullptr;
}

bool is_mouse_on_widgets(const sf::RenderWindow & window, const tgui::Gui & gui, bool panels_shown)
{
    static bool started_on_gui = false;
    static bool mouse_was_pressed = false;

	const sf::Vector2f mouse(input::mousePosition(window));
	const bool mouse_currently_over_gui = isOnPanel(gui, panels_shown, mouse.x, mouse.y);

    bool mouse_pressed = input::isMouseDown(sf::Mouse::Left) || input::isMouseDown(sf::Mouse::Right);
    
    if (mouse_pressed && !mouse_was_pressed)
    {
        started_on_gui = mouse_currently_over_gui;
    }
    
    if (!mouse_pressed)
    {
        started_on_gui = false;
    }

    mouse_was_pressed = mouse_pressed;

	return mouse_currently_over_gui || started_on_gui;
}

// Names for scripts (UDP UI). Options have the same name as in UDP SET.
void Space::nameWidgets()
{
	simInfo->setWidgetName("sim_info");
	toolInfo->setWidgetName("ship_tool");
	saveStateInfo->setWidgetName("save_message");
	for (int i = 0; i < 3; ++i)
		eventLabels[i]->setWidgetName("event_" + std::to_string(i + 1));
	functions->setWidgetName("tools");
	newPlanetInfo->setWidgetName("tool_info");
	objectTypeSelector->setWidgetName("object_type");
	objectMadeOfSelector->setWidgetName("object_made_of");
	massSlider->setWidgetName("mass");
	speedStrip->setWidgetName("speed_buttons");

	editObjectButton->setWidgetName("edit_button");
	optionsButton->setWidgetName("options_button");
	insightButton->setWidgetName("insight_button");
	clearButton->setWidgetName("clear_button");
	scenarioButton->setWidgetName("scenario_button");
	scenarioMenu->setWidgetName("scenarios");
	scenarioQuestion->setWidgetName("scenario_question");
	deleteQuestion->setWidgetName("delete_scenario_question");
	saveScenarioButton->setWidgetName("save_scenario_button");
	saveScenarioDialog->setWidgetName("save_scenario");
	saveScenarioTitle->setWidgetName("save_scenario_title");
	saveScenarioDescription->setWidgetName("save_scenario_description");
	saveScenarioMessage->setWidgetName("save_scenario_message");
	quitDialog->setWidgetName("quit_dialog");

	optionsMenu->setWidgetName("options");
	gravityCheckBox->setWidgetName("gravity");
	heatCheckBox->setWidgetName("heat");
	bloomCheckBox->setWidgetName("bloom");
	autoBound->setWidgetName("autobound");
	autoBoundSizeLabel->setWidgetName("autobound_size_label");
	autoBoundSizeSlider->setWidgetName("autobound_size");
	fuelBurnLabel->setWidgetName("fuel_burn_label");
	fuelBurnSlider->setWidgetName("fuel_burn");
	lifeRateLabel->setWidgetName("life_rate_label");
	lifeRateSlider->setWidgetName("life_rate");
	temperatureUnitLabel->setWidgetName("temperature_unit_label");
	temperatureUnitSelector->setWidgetName("temperature_unit");
	maxParticlesLabel->setWidgetName("max_particles_label");
	maxParticlesSlider->setWidgetName("max_particles");
	diagnosticsButton->setWidgetName("diagnostics_button");
	gravityLayerCheckBox->setWidgetName("layer_gravity");
	temperatureLayerCheckBox->setWidgetName("layer_temperature");
	gravityVectorsLayerCheckBox->setWidgetName("layer_gravity_vectors");
	lifeLayerCheckBox->setWidgetName("layer_life");
	trailsLayerCheckBox->setWidgetName("layer_trails");
	habitabilityLayerCheckBox->setWidgetName("layer_habitability");
	orbitLayerCheckBox->setWidgetName("layer_orbit");
	rocheLayerCheckBox->setWidgetName("layer_roche");
	lagrangeLayerCheckBox->setWidgetName("layer_lagrange");
	vizDensityLabel->setWidgetName("viz_density_label");
	vizDensitySlider->setWidgetName("viz_density");
	predBodiesLabel->setWidgetName("pred_bodies_label");
	predBodiesSlider->setWidgetName("pred_bodies");
	predMassRatioLabel->setWidgetName("pred_mass_ratio_label");
	predMassRatioSlider->setWidgetName("pred_mass_ratio");
	predCorridorLabel->setWidgetName("pred_corridor_label");
	predCorridorSlider->setWidgetName("pred_corridor");
}

void Space::runSim(sf::Vector2i window_size, bool fullscreen, int udp_port)
{
	sf::RenderWindow window;

	const sf::ContextSettings smoothEdges(0, 0, BloomEffect::ANTIALIASING);
	if (testmode::isEnabled())
		window.create(testmode::createHiddenWindow(window_size.x, window_size.y), smoothEdges);
	else window.create(sf::VideoMode(window_size.x, window_size.y), "Gravity Simulator",
		fullscreen ? sf::Style::Fullscreen : sf::Style::Default, smoothEdges);
	if (!window.isOpen())
	{
		const std::string detail = std::to_string(window_size.x) + "x" + std::to_string(window_size.y);
		diag::error("Window", "Failed to create window", detail);
		diag::flush();
		diag::fatalMessageBox("Gravity Simulator - Error",
			"Could not create the game window (" + detail + ").");
		return;
	}
	// Fullscreen gets another size when the monitor does not have this one.
	window_size = sf::Vector2i(window.getSize());

	// Apply persisted "Show console output" preference early (no-op in Debug
	// where the process already has a terminal console).
	console::apply(config.show_console);

	sf::View mainView;
	// Test mode paces itself at the end of the loop, so commands are answered at once.
	window.setFramerateLimit(testmode::isEnabled() ? 0 : FRAMERATE);
	if (testmode::isEnabled())
	{
		config.paused = true;
		input::useVirtual();
	}
	mainView.setSize(window_size.x, window_size.y);
	mainView.setCenter(0, 0);
	window.setView(mainView);
	sf::Clock clock;

	//LOADING GUI
	tgui::Gui gui{ window };
	gui.setFont(tgui::Font(diag::resolveResourcePath("sansation.ttf")));
	initSetup();
	object_info.setup(*this, gui);
	system_insight.setup(*this, gui);
	gui.add(simInfo);
	gui.add(toolInfo);
	gui.add(saveStateInfo);
	for (auto& lbl : eventLabels) gui.add(lbl);
	gui.add(functions);
	gui.add(editObjectButton);
	gui.add(newPlanetInfo);
	gui.add(objectTypeSelector);
	gui.add(objectMadeOfSelector);
	gui.add(massSlider);
	gui.add(speedStrip);

	gui.add(optionsMenu);
	// Same centered placement as Space::initSetup() (menu is 380x438).
	optionsMenu->setPosition("50% - 190", "50% - 219");
	gui.add(optionsButton);
	gui.add(insightButton);
	gui.add(clearButton);
	gui.add(scenarioButton);
	gui.add(scenarioMenu);
	gui.add(scenarioQuestion);
	gui.add(deleteQuestion);
	gui.add(saveScenarioDialog);
	gui.add(quitDialog);
	nameWidgets();
	// Diagnostics overlay (toast/badge/log window) added after everything else
	// so it draws on top and is covered by is_mouse_on_widgets automatically.
	diagnostics_ui = std::make_unique<DiagnosticsUi>(gui, window, *this);
	diagnostics_ui->init();


	bloom.init(window_size.x, window_size.y);
	shapes.init();

	// Visualization layers (gravity potential, steady-state temperature, gravity vectors, life drawing, trails, habitability, orbit, Roche limit, Lagrange points)
	VisualizationManager visualizations;
	this->visualizations = &visualizations;

	// UDP command server
	std::unique_ptr<UdpCommandServer> udpServer;
	if (udp_port > 0 || testmode::isEnabled())
	{
		udpServer = std::make_unique<UdpCommandServer>(static_cast<unsigned short>(udp_port));
		if (!udpServer->start())
			udpServer.reset();
		else
			testmode::writePort(udpServer->getPort());
	}

	sf::Event event;
	bool ticker_click_consumed = false;
	// The last single click on the event ticker. A double click is for its world: by the second click the rows
	// may have moved down, and Object Info may be under the mouse.
	struct { int target{ -1 }; int row{ -1 }; sf::Vector2i at; sf::Clock since; } ticker_click;
	// The object editor closes when its body is gone. What is still being typed then is not for the hotkeys.
	bool was_typing = false;
	bool hotkeys_held_back = false;
	sf::Clock since_key;
	bool editButtonWasVisible = false;
	while (window.isOpen())
	{
		const simrng::StreamScope random(simrng::Stream::Interface); // except in update() and UDP commands
		const sf::Clock frameClock;
		if (testmode::isEnabled())
		{
			testmode::pumpMessages();
			if (!udpServer || testmode::isAbandoned(udpServer->secondsSinceCommand()))
				window.close();
		}

		// Focus lost mid-drag: cancel it instead of treating it as a release.
		if (input::update(window))
			cancelFunction();
		if (!input::isFocused())
		{
			ship.is_charging = false;
			ship.charge_level = 0.0;
		}

		timestep = config.paused ? 0.f : std::clamp(config.timestep_slider_value, 0.f, MAX_TIMESTEP);

		// Check if mouse is inside the window bounds
		sf::Vector2i mousePos = input::mousePosition(window);
		bool mouse_in_window = mousePos.x >= 0 && mousePos.y >= 0
			&& mousePos.x < static_cast<int>(window.getSize().x)
			&& mousePos.y < static_cast<int>(window.getSize().y);

        is_mouse_on_gui = !mouse_in_window || is_mouse_on_widgets(window, gui, config.show_gui);

		// Event ticker hover: rows whose target planet still exists are interactive.
		int newHovered = -1;
		if (config.show_gui && mouse_in_window)
		{
			const auto front = frontPanelAt(gui, true, static_cast<float>(mousePos.x), static_cast<float>(mousePos.y));
			for (int i = 0; i < 3 && static_cast<size_t>(i) < life_events.size(); ++i)
			{
				const auto& ev = life_events[i];
				if (ev.target_id < 0 || !findPlanetPtr(ev.target_id))
					continue;
				if (front == eventLabels[i])
				{
					newHovered = i;
					break;
				}
			}
		}
		if (newHovered != hovered_event)
		{
			hovered_event = newHovered;
			for (int i = 0; i < 3; ++i)
				eventLabels[i]->getRenderer()->setBackgroundColor(
					i == hovered_event ? sf::Color(80, 80, 80, 180) : sf::Color(0, 0, 0, 110));
		}
		if (hovered_event >= 0)
			is_mouse_on_gui = true;

		FunctionContext context
		{
			.type = getSelectedFunction(functions),
			.space = *this,
			.spaceship = ship,
			.view = mainView,
			.window = window,
			.mouse_pos_window = input::mousePosition(window),
			.mouse_pos_world = window.mapPixelToCoords(input::mousePosition(window), mainView),
			.is_mouse_on_widgets = is_mouse_on_gui,
			.mass_slider = massSlider,
			.object_type_selector = objectTypeSelector,
			.made_of_selector = objectMadeOfSelector,
			.new_object_info = newPlanetInfo,
			.bound = bound,
			.zoom = click_and_drag_handler.get_zoom()
		};

		if (was_typing && !object_info.is_typing())
		{
			hotkeys_held_back = true;
			since_key.restart();
		}
		while (input::pollEvent(window, event))
		{
			input::handleEvent(event);

			if (event.type == sf::Event::MouseButtonPressed)
				hotkeys_held_back = false;
			else if (event.type == sf::Event::KeyPressed || event.type == sf::Event::KeyReleased)
				hotkeys_held_back = hotkeys_held_back && since_key.restart() < sf::seconds(1.f);

			if (event.type == sf::Event::Closed)
				window.close();

			// Clicking a hovered event ticker row opens the info panel for its planet, a double click also
			// moves the camera there. Consume the press and matching release so the active tool doesn't also react.
			if (event.type == sf::Event::MouseButtonPressed && event.mouseButton.button == sf::Mouse::Left
				&& !ticker_click_consumed)
			{
				const sf::Vector2i at(event.mouseButton.x, event.mouseButton.y);
				const bool second = ticker_click.target >= 0 && config.show_gui
					&& (hovered_event == ticker_click.row || hovered_event < 0)
					&& std::abs(at.x - ticker_click.at.x) <= 4 && std::abs(at.y - ticker_click.at.y) <= 4
					&& ticker_click.since.getElapsedTime() < static_cast<sf::Time>(tgui::getDoubleClickTime());
				if (second)
				{
					system_insight.go_to(ticker_click.target);
					ticker_click.target = -1;
					ticker_click_consumed = true;
					continue;
				}
				ticker_click.target = -1;
				if (hovered_event >= 0 && static_cast<size_t>(hovered_event) < life_events.size())
				{
					const int target = life_events[hovered_event].target_id;
					if (target >= 0 && findPlanetPtr(target))
					{
						object_info.activate(target);
						ticker_click = { target, hovered_event, at, sf::Clock() };
						ticker_click_consumed = true;
						continue;
					}
				}
			}
			if (event.type == sf::Event::MouseButtonReleased && event.mouseButton.button == sf::Mouse::Left
				&& ticker_click_consumed)
			{
				ticker_click_consumed = false;
				continue;
			}

			if (event.type == sf::Event::Resized)
			{
				bloom.resize(event.size.width, event.size.height);
				mainView.setSize(sf::Vector2f(sf::Vector2u(event.size.width, event.size.height)) * click_and_drag_handler.get_zoom());
			}

			if (saveScenarioDialog->isVisible())
			{
				if (event.type == sf::Event::KeyReleased && event.key.code == sf::Keyboard::Escape)
					saveScenarioDialog->setVisible(false);
			}
			else if (!hotkeys_held_back && !object_info.is_typing() && !system_insight.is_focused())
				hotkeys(event, mainView, window);

			const bool is_press = event.type == sf::Event::MouseButtonPressed;
			const bool is_wheel = event.type == sf::Event::MouseWheelScrolled;
			const bool on_panel = (is_press && isOnPanel(gui, config.show_gui, event.mouseButton.x, event.mouseButton.y))
				|| (is_wheel && isOnPanel(gui, config.show_gui, event.mouseWheelScroll.x, event.mouseWheelScroll.y));
			if (is_wheel)
			{
				// Scrolling over GUI panels (e.g. System Insight table) must not zoom the world.
				if (!is_mouse_on_gui)
					click_and_drag_handler.update(mainView, window, event, !object_tracker.is_active());
			}
			else if (!(is_press && on_panel))
			{
				// Dragging the view stops following. Until then the moves are held back, so that the drag then
				// starts from where the view was grabbed.
				if (click_and_drag_handler.drag_distance(event) > FOLLOW_DETACH_DISTANCE)
					object_tracker.deactivate();
				if (!object_tracker.is_active() || event.type != sf::Event::MouseMoved)
					click_and_drag_handler.update(mainView, window, event);
			}

			// Hidden panels get no clicks and no wheel, but still the release of a button pressed before F1.
			if (config.show_gui || on_panel || !(is_press || is_wheel))
				gui.handleEvent(event);
			else if (is_press)
				gui.unfocusAllWidgets(); // as a click next to the panels does
			if (event.type == sf::Event::MouseButtonReleased)
				releaseKeyboard(gui);

			const bool is_mouse_button = event.type == sf::Event::MouseButtonPressed
				|| event.type == sf::Event::MouseButtonReleased;
			if (!is_mouse_button || !input::isFocusClick())
				giveFunctionEvent(context, event);
		}
		input::endEvents();
		was_typing = object_info.is_typing();

		window.setView(mainView);

		flushPlanets();

		if (resetRequested)
		{
			resetRequested = false;
			full_reset(mainView, window);
			window.setView(mainView);
		}

		if (saveScenarioRequested)
		{
			saveScenarioRequested = false;
			saveScenarioFromDialog(mainView);
		}
		if (requestedScenario)
		{
			const Scenario scenario = *requestedScenario;
			requestedScenario.reset();
			std::string err;
			if (!startScenario(scenario, mainView, err))
				diag::error("Scenarios", "Could not load " + scenario.title, err);
		}

		if (udpServer && udpServer->processCommands(*this, mainView, window, gui))
			syncConfigToWidgets();

		camera_director.update(*this, mainView);

		if (object_tracker.is_active())
			object_tracker.update(*this, mainView);

		system_insight.update(*this, mainView, window);
		object_info.updatePartner(*this);

		updateInfoBox();
		const bool editButtonVisible = object_info.is_active();
		editObjectButton->setVisible(editButtonVisible);
		if (editButtonVisible != editButtonWasVisible)
		{
			// Group the bottom-right icons together when the middle (edit) button is absent.
			insightButton->setPosition(editButtonVisible ? "100% - 101" : "100% - 68", "100% - 33");
			scenarioButton->setPosition(editButtonVisible ? "100% - 134" : "100% - 101", "100% - 33");
			clearButton->setPosition(editButtonVisible ? "100% - 167" : "100% - 134", "100% - 33");
			editButtonWasVisible = editButtonVisible;
		}
		if (diagnostics_ui)
			diagnostics_ui->update(*this);

		const sf::Clock drawClock;

		body_renderer.updateInflow(planets, [this](const Planet& hole) { return matterFallingInto(hole); });

		LayerContext picture{ *this, window, bloom, mainView, click_and_drag_handler.get_zoom() };
		// Anchor the unified layer indicator panel 8px left of the leftmost
		// visible bottom-right icon, with its bottom aligned to the icon row.
		{
			const sf::Vector2f optionsPos = optionsButton->getAbsolutePosition();
			const sf::Vector2f insightPos = insightButton->getAbsolutePosition();
			const sf::Vector2f clearPos = clearButton->getAbsolutePosition();
			float leftmostIconX = std::min({ optionsPos.x, insightPos.x, clearPos.x });
			if (editButtonVisible)
				leftmostIconX = std::min(leftmostIconX, editObjectButton->getAbsolutePosition().x);
			const float iconBottom = optionsPos.y + optionsButton->getSize().y;
			const sf::Vector2f winSize(static_cast<float>(window.getSize().x),
				static_cast<float>(window.getSize().y));
			picture.layerIndicatorRightInset = winSize.x - (leftmostIconX - 8.0f);
			picture.layerIndicatorBottomInset = winSize.y - iconBottom;
		}
		const auto placed = mouse_in_window ? bodyBeingPlaced(context) : std::nullopt;
		if (placed)
			picture.placedBody = &*placed;
		visualizations.update(picture);

		dust_in_view.clear();
		drawWorld(picture);

		// Draw overlays directly to window (not bloomed)
		executeFunction(context);

		if (object_info.is_active())
			object_info.render(*this, window);

		if (config.show_gui)
			system_insight.render(*this, window, mainView);

		if (config.show_gui)
			drawEventLink(window, mainView);

		// Panels are made for exact pixels: antialiasing would blur their thin lines.
		glDisable(GL_MULTISAMPLE);
		if (config.show_gui)
			visualizations.drawLegends(picture);

		if (config.show_gui)
			gui.draw();
		else if (diagnostics_ui)
			diagnostics_ui->drawFallback(window);
		glEnable(GL_MULTISAMPLE);

		if (udpServer)
			udpServer->saveShots(window);
		draw_ms = drawClock.getElapsedTime().asMicroseconds() / 1000.0;

		window.display();
		input::frameDrawn();

		if (timestep != 0.0)
		{
			const sf::Clock updateClock;
			update();
			update_ms = updateClock.getElapsedTime().asMicroseconds() / 1000.0;
		}

		if (testmode::isEnabled() && udpServer)
		{
			// Same pace as the game; while paused a command ends the wait early.
			const auto left = sf::microseconds(1000000 / FRAMERATE) - frameClock.getElapsedTime();
			if (left > sf::Time::Zero && timestep != 0.0)
				sf::sleep(left);
			else if (left > sf::Time::Zero)
				udpServer->waitForCommand(std::chrono::milliseconds(left.asMilliseconds() + 1));
		}

		sf::Time time = clock.getElapsedTime();

		if (iteration % FRAMERATE_CHECK_DELTAFRAME == 0) 
			fps = 1.0f / time.asSeconds();

		clock.restart().asSeconds();
	}

	// Release TGUI diagnostic widgets before gui/window are destroyed.
	diagnostics_ui.reset();
	this->visualizations = nullptr;
}
