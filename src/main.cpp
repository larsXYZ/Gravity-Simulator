#include "space.h"
#include "StringConstants.h"
#include "rng.h"
#include "diagnostics.h"
#include <exception>
#include <fstream>
#include <filesystem>
#include <cstdlib>
#include <SFML/Graphics.hpp>
#include <SFML/Window.hpp>
#include <TGUI/TGUI.hpp>
#include <TGUI/Backend/SFML-Graphics.hpp>

namespace LauncherConfig
{
    const sf::Vector2i WindowSize = {300, 195};
    const sf::Color BackgroundColor = sf::Color(20, 20, 20);
    const int FramerateLimit = 10;
    const std::string FontPath = "sansation.ttf";
    
    namespace Title
    {
        const sf::Vector2f Position = {-5, 0};
        const int CharacterSize = 30;
        const std::string Text = " GRAVITY SIMULATOR ";
    }
    
    namespace Version
    {
        const sf::Vector2f Position = {247, 33};
        const int CharacterSize = 25;
        const std::string Text = "v1.4";
        const sf::Color Color = sf::Color(160, 90, 255);
    }

    namespace Resolution
    {
        constexpr int DEFAULT_WIDTH = 640;
        constexpr int DEFAULT_HEIGHT = 480;
        constexpr int WIDTH_2560 = 2560;
        constexpr int HEIGHT_2560 = 1440;
        constexpr int WIDTH_1920 = 1920;
        constexpr int HEIGHT_1080 = 1080;
        constexpr int WIDTH_1366 = 1366;
        constexpr int HEIGHT_768 = 768;
    }
}


void start(sf::RenderWindow& settingScreen, tgui::ListBox::Ptr resolutionList, tgui::ListBox::Ptr windowModeList, tgui::EditBox::Ptr customResX, tgui::EditBox::Ptr customResY);

std::string getSettingsPath()
{
	const char* appData = std::getenv("APPDATA");
	if (!appData)
		return "settings.txt";

	std::filesystem::path dir = std::filesystem::path(appData) / "Gravity-Simulator";

	if (!std::filesystem::exists(dir))
	{
		try
		{
			std::filesystem::create_directories(dir);
		}
		catch (...)
		{
			diag::warn("Settings", "Could not create settings directory", dir.string());
			return "settings.txt";
		}
	}

	return (dir / "settings.txt").string();
}

struct SavedLauncherSettings
{
	bool valid{ false };
	bool fullscreen{ false };
	int width{ 0 };
	int height{ 0 };
};

SavedLauncherSettings readSavedSettings()
{
	SavedLauncherSettings out;
	const std::string path = getSettingsPath();
	std::ifstream file(path);
	if (file.fail())
	{
		std::error_code ec;
		if (std::filesystem::exists(path, ec) && !ec)
			diag::warn("Settings", "settings.txt could not be read; using defaults", path);
		return out;
	}

	std::string m, x, y;
	if (!(file >> m >> x >> y))
	{
		diag::warn("Settings", "settings.txt could not be parsed; using defaults", path);
		return out;
	}

	char* endX = nullptr;
	char* endY = nullptr;
	const long w = std::strtol(x.c_str(), &endX, 10);
	const long h = std::strtol(y.c_str(), &endY, 10);
	if (endX == x.c_str() || endY == y.c_str() || w <= 0 || h <= 0 || w > 100000 || h > 100000)
	{
		diag::warn("Settings", "Invalid settings.txt values; using defaults", path);
		return out;
	}

	out.valid = true;
	out.fullscreen = (m == "f");
	out.width = static_cast<int>(w);
	out.height = static_cast<int>(h);
	return out;
}

void getPrevSettings(tgui::EditBox::Ptr& customResX, tgui::EditBox::Ptr& customResY, tgui::ListBox::Ptr& resolutionList, tgui::ListBox::Ptr& windowModeList)
{
	const SavedLauncherSettings saved = readSavedSettings();
	if (!saved.valid)
		return;

	windowModeList->setSelectedItemByIndex(saved.fullscreen ? 0 : 1);

	const std::string x = std::to_string(saved.width);
	const std::string y = std::to_string(saved.height);
	customResX->setText(x);
	customResY->setText(y);

	const auto& items = resolutionList->getItems();
	if (auto match = std::find(items.begin(), items.end(), x + " x " + y);
		match != items.end())
		resolutionList->setSelectedItem(*match);
	else
		resolutionList->setSelectedItem("CUSTOM");
}

void saveSettings(int x, int y, bool fullscreen)
{
	const std::string path = getSettingsPath();
	std::ofstream file;
	file.open(path);

	if (file.fail())
	{
		diag::error("Settings", "Could not save settings", path);
		return;
	}

	if (fullscreen) 
		file << "f" << " " << x << " " << y;
	else
		file << "w" << " " << x << " " << y;

	file.close();
	if (file.fail())
		diag::error("Settings", "Could not save settings", path);
}

void setup(sf::RenderWindow& s, sf::Text& t, sf::Font& tf, sf::Text& v, tgui::ListBox::Ptr& resolutionList, tgui::ListBox::Ptr& windowModeList, tgui::EditBox::Ptr& customResX, tgui::EditBox::Ptr& customResY, tgui::Button::Ptr& b, tgui::Gui& sg)
{
	diag::loadAppFont(tf, LauncherConfig::FontPath);

	//WINDOW
	s.setFramerateLimit(LauncherConfig::FramerateLimit);

	//TITLE
	t.setFont(tf);
	t.setPosition(LauncherConfig::Title::Position);
	t.setStyle(sf::Text::Underlined);
	t.setString(LauncherConfig::Title::Text);
	t.setCharacterSize(LauncherConfig::Title::CharacterSize);

	//VERSIONTEXT
	v.setFont(tf);
	v.setFillColor(LauncherConfig::Version::Color);
	v.setPosition(LauncherConfig::Version::Position);
	v.setString(LauncherConfig::Version::Text);
	v.setCharacterSize(LauncherConfig::Version::CharacterSize);

	//GUI
	tgui::Font font(LauncherConfig::FontPath);
	sg.setFont(font);
	sg.add(resolutionList);
	sg.add(windowModeList);
	sg.add(customResX);
	sg.add(customResY);
	sg.add(b);

	//VIDEOMODE
	windowModeList->getScrollbar()->setPolicy(tgui::Scrollbar::Policy::Never);
	windowModeList->setPosition(20, 80);
	windowModeList->setItemHeight(15);
	windowModeList->setSize(95, 30);
	windowModeList->setTextSize(15);
	windowModeList->addItem(StringConstants::MODE_FULLSCREEN);
	windowModeList->addItem(StringConstants::MODE_WINDOWED);
	windowModeList->setSelectedItemByIndex(0);

	//RESOLUTIONS
	resolutionList->getScrollbar()->setPolicy(tgui::Scrollbar::Policy::Never);
	resolutionList->setPosition(20, 115);
	resolutionList->setItemHeight(15);
	resolutionList->setTextSize(15);

	resolutionList->addItem(StringConstants::RES_2560x1440);
	resolutionList->addItem(StringConstants::RES_1920x1080);
	resolutionList->addItem(StringConstants::RES_1366x768);
	resolutionList->addItem(StringConstants::RES_CUSTOM);
	resolutionList->setSize(95, resolutionList->getItemCount() * 15);
	resolutionList->setFocusable(false);

	//CUSTOM RESOLUTION
	customResX->setDefaultText("X");
	customResX->setPosition(125, 140);
	customResX->setSize(50, 15);
	customResX->setTextSize(15);
	customResX->setMaximumCharacters(4);
	
	customResY->setDefaultText("Y");
	customResY->setPosition(125, 160);
	customResY->setSize(50, 15);
	customResY->setTextSize(15);
	customResY->setMaximumCharacters(4);

	//STARTBUTTON
	b->setPosition(185, 140);
	b->setSize(95, 35);
	b->setText("START");
	b->setTextSize(15);
	b->onPress([&s, resolutionList, windowModeList, customResX, customResY](){start(s, resolutionList, windowModeList, customResX, customResY); });
}

void start(sf::RenderWindow& settingScreen, tgui::ListBox::Ptr resolutionList, tgui::ListBox::Ptr windowModeList, tgui::EditBox::Ptr customResX, tgui::EditBox::Ptr customResY)
{
	int x = LauncherConfig::Resolution::DEFAULT_WIDTH;
	int y = LauncherConfig::Resolution::DEFAULT_HEIGHT;

	if (resolutionList->getSelectedItem() == StringConstants::RES_2560x1440)
	{
		x = LauncherConfig::Resolution::WIDTH_2560;
		y = LauncherConfig::Resolution::HEIGHT_2560;
	}
	else if (resolutionList->getSelectedItem() == StringConstants::RES_1920x1080)
	{
		x = LauncherConfig::Resolution::WIDTH_1920;
		y = LauncherConfig::Resolution::HEIGHT_1080;
	}
	else if (resolutionList->getSelectedItem() == StringConstants::RES_1366x768)
	{
		x = LauncherConfig::Resolution::WIDTH_1366;
		y = LauncherConfig::Resolution::HEIGHT_768;
	}
	else if (resolutionList->getSelectedItem() == StringConstants::RES_CUSTOM)
	{
		x = static_cast<int>(Space::convertStringToDouble(customResX->getText().toStdString()));
		y = static_cast<int>(Space::convertStringToDouble(customResY->getText().toStdString()));
		if (x <= 0) x = LauncherConfig::Resolution::DEFAULT_WIDTH;
		if (y <= 0) y = LauncherConfig::Resolution::DEFAULT_HEIGHT;
	}

	//STARTING
	const auto fullscreen = (windowModeList->getSelectedItemIndex() == 0);
	saveSettings(x, y, fullscreen);

	settingScreen.close();

	Space space;
	space.runSim({x, y}, fullscreen);
	diag::flush();
	exit(0);
}

void evaluateCustomResolutionInputsVisibility(tgui::ListBox::Ptr resSetup,
	tgui::EditBox::Ptr customResX,
	tgui::EditBox::Ptr customResY)
{
	const bool isCustom = resSetup->getSelectedItem() == StringConstants::RES_CUSTOM;
	customResX->setVisible(isCustom);
	customResY->setVisible(isCustom);
}

void evaluateStartButtonVisibility(tgui::ListBox::Ptr resSetup,
	tgui::EditBox::Ptr customResX,
	tgui::EditBox::Ptr customResY,
	tgui::Button::Ptr startButton)
{
	const bool canStart = resSetup->getSelectedItem() != "" &&
		!(resSetup->getSelectedItem() == StringConstants::RES_CUSTOM &&
			(customResX->getText() == "" || customResY->getText() == ""));
	startButton->setVisible(canStart);
}


void runLauncher()
{
	sf::RenderWindow settingScreen;
	settingScreen.create(sf::VideoMode(LauncherConfig::WindowSize.x, LauncherConfig::WindowSize.y), "", sf::Style::None);
	if (!settingScreen.isOpen())
	{
		const std::string detail = std::to_string(LauncherConfig::WindowSize.x) + "x" + std::to_string(LauncherConfig::WindowSize.y);
		diag::error("Window", "Failed to create launcher window", detail);
		diag::flush();
		diag::fatalMessageBox("Gravity Simulator - Error",
			"Could not create the launcher window (" + detail + ").\n\nDetails were written to:\n" + diag::logPath());
		return;
	}
	tgui::Gui settingGUI{ settingScreen };
	sf::Event event;
	sf::Text title;
	sf::Text version;
	sf::Font titleFont;
	tgui::ListBox::Ptr resSetup = std::make_shared<tgui::ListBox>();
	tgui::ListBox::Ptr modeSetup = std::make_shared<tgui::ListBox>();
	tgui::EditBox::Ptr customResX = std::make_shared<tgui::EditBox>();
	tgui::EditBox::Ptr customResY = std::make_shared<tgui::EditBox>();
	tgui::Button::Ptr startButton = std::make_shared<tgui::Button>();

	setup(settingScreen, title, titleFont, version, resSetup, modeSetup, customResX, customResY, startButton, settingGUI);
	getPrevSettings(customResX,customResY,resSetup,modeSetup);

	while (settingScreen.isOpen())
	{
		while (settingScreen.pollEvent(event))
		{
			settingGUI.handleEvent(event);

			if (event.type == sf::Event::Closed || sf::Keyboard::isKeyPressed(sf::Keyboard::Escape))
			{
				settingScreen.close();
				diag::flush();
				exit(0);
			}
		}

		evaluateCustomResolutionInputsVisibility(resSetup, customResX, customResY);
		evaluateStartButtonVisibility(resSetup, customResX, customResY, startButton);

		settingScreen.clear(LauncherConfig::BackgroundColor);
		settingScreen.draw(title);
		settingScreen.draw(version);
		settingGUI.draw();
		settingScreen.display();

		if (startButton->isVisible() && sf::Keyboard::isKeyPressed(sf::Keyboard::Return))
			start(settingScreen, resSetup, modeSetup, customResX, customResY);
	}
}

void runDirect(int width, int height, bool fullscreen, int udp_port = 0, int seed = -1)
{
    // Direct/CLI launches only read saved launcher settings as fallbacks; they
    // never overwrite the launcher's remembered choices (only the launcher
    // START button saves settings.txt).
    //
    // Initialize TGUI backend before Space construction (Space creates TGUI widgets in member initializers)
    sf::RenderWindow tempWin;
    tempWin.create(sf::VideoMode(1, 1), "", sf::Style::None);
    tgui::Gui tempGui{tempWin};

    Space space;
    if (seed >= 0)
    {
        simrng::seed(static_cast<uint32_t>(seed));
        space.config.rng_seed = static_cast<uint32_t>(seed);
    }
    tempWin.close();
    space.runSim({width, height}, fullscreen, udp_port);
}

void runWithArgs(int argc, char** argv)
{
    // Usage: Gravity-Simulator [--skip-launcher] [--width W] [--height H] [--fullscreen|--windowed] [--udp-server PORT] [--seed N]
    int width = 0, height = 0;
    bool fullscreen = false;
    bool fullscreenExplicit = false;
    bool skip = false;
    int udp_port = 0;
    int seed = -1;

    for (int i = 1; i < argc; i++)
    {
        std::string arg = argv[i];
        if (arg == "--skip-launcher") skip = true;
        else if (arg == "--fullscreen") { fullscreen = true; fullscreenExplicit = true; }
        else if (arg == "--windowed") { fullscreen = false; fullscreenExplicit = true; }
        else if (arg == "--width" && i + 1 < argc) width = std::atoi(argv[++i]);
        else if (arg == "--height" && i + 1 < argc) height = std::atoi(argv[++i]);
        else if (arg == "--udp-server" && i + 1 < argc) udp_port = std::atoi(argv[++i]);
        else if (arg == "--seed" && i + 1 < argc) seed = std::atoi(argv[++i]);
    }

    if (skip)
    {
        // Use saved settings as fallback for anything not explicitly passed on
        // the command line (width/height/window mode).
        const SavedLauncherSettings saved = readSavedSettings();
        if (saved.valid)
        {
            if (width <= 0) width = saved.width;
            if (height <= 0) height = saved.height;
            if (!fullscreenExplicit) fullscreen = saved.fullscreen;
        }
        if (width <= 0) width = 1366;
        if (height <= 0) height = 768;
        runDirect(width, height, fullscreen, udp_port, seed);
    }
    else
    {
        runLauncher();
    }
}

#ifdef _DEBUG
int main(int argc, char** argv)
{
    diag::init();
    try
    {
        runWithArgs(argc, argv);
        return 0;
    }
    catch (const std::exception& e)
    {
        diag::error("Startup", "Fatal error", e.what());
        diag::flush();
        diag::fatalMessageBox("Gravity Simulator - Error",
            std::string("Gravity Simulator encountered a fatal error:\n\n") + e.what() +
            "\n\nDetails were written to:\n" + diag::logPath());
        return 1;
    }
    catch (...)
    {
        diag::error("Startup", "Fatal unknown error");
        diag::flush();
        diag::fatalMessageBox("Gravity Simulator - Error",
            std::string("Gravity Simulator encountered an unknown fatal error.\n\nLog file:\n") + diag::logPath());
        return 1;
    }
}
#else
#include <windows.h>

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    diag::init();
    try
    {
        std::string cmdLine(lpCmdLine ? lpCmdLine : "");
        if (cmdLine.find("--skip-launcher") != std::string::npos)
        {
            int width = 0, height = 0;
            bool fullscreen = false;
            bool fullscreenExplicit = false;
            int udp_port = 0;

            if (cmdLine.find("--fullscreen") != std::string::npos) { fullscreen = true; fullscreenExplicit = true; }
            else if (cmdLine.find("--windowed") != std::string::npos) { fullscreen = false; fullscreenExplicit = true; }

            auto parseValue = [&](const std::string& key) -> int {
                auto pos = cmdLine.find(key);
                if (pos == std::string::npos) return 0;
                pos += key.size();
                while (pos < cmdLine.size() && cmdLine[pos] == ' ') pos++;
                return std::atoi(cmdLine.c_str() + pos);
            };
            width = parseValue("--width");
            height = parseValue("--height");
            udp_port = parseValue("--udp-server");
            int seed = (cmdLine.find("--seed") != std::string::npos) ? parseValue("--seed") : -1;

            const SavedLauncherSettings saved = readSavedSettings();
            if (saved.valid)
            {
                if (width <= 0) width = saved.width;
                if (height <= 0) height = saved.height;
                if (!fullscreenExplicit) fullscreen = saved.fullscreen;
            }
            if (width <= 0) width = 1366;
            if (height <= 0) height = 768;
            runDirect(width, height, fullscreen, udp_port, seed);
        }
        else
        {
            runLauncher();
        }
        return 0;
    }
    catch (const std::exception& e)
    {
        diag::error("Startup", "Fatal error", e.what());
        diag::flush();
        diag::fatalMessageBox("Gravity Simulator - Error",
            std::string("Gravity Simulator encountered a fatal error:\n\n") + e.what() +
            "\n\nDetails were written to:\n" + diag::logPath());
        return 1;
    }
    catch (...)
    {
        diag::error("Startup", "Fatal unknown error");
        diag::flush();
        diag::fatalMessageBox("Gravity Simulator - Error",
            std::string("Gravity Simulator encountered an unknown fatal error.\n\nLog file:\n") + diag::logPath());
        return 1;
    }
}
#endif