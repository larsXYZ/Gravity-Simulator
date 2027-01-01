#include "udp_server.h"
#include "space.h"
#include "rng.h"
#include "diagnostics.h"
#include "input.h"
#include "test_mode.h"
#include "ui_control.h"
#include <sstream>
#include <iostream>
#include <fstream>
#include <cmath>
#include <optional>
#include <algorithm>
#include <filesystem>

UdpCommandServer::UdpCommandServer(unsigned short port) : port(port) {}

UdpCommandServer::~UdpCommandServer()
{
    stop();
}

bool UdpCommandServer::start()
{
    recvSocket.setBlocking(false);
    if (recvSocket.bind(port, sf::IpAddress::LocalHost) != sf::Socket::Done)
    {
        diag::error("UDP", "Failed to bind UDP port " + std::to_string(port), "Port may already be in use");
        return false;
    }

    port = recvSocket.getLocalPort(); // chosen by the system when 0 was asked for
    running = true;
    listenerThread = std::thread(&UdpCommandServer::listenerLoop, this);
    diag::info("UDP", "Listening on port " + std::to_string(port));
    return true;
}

void UdpCommandServer::stop()
{
    running = false;
    if (listenerThread.joinable())
        listenerThread.join();
    recvSocket.unbind();
}

void UdpCommandServer::listenerLoop()
{
    std::vector<char> buffer(sf::UdpSocket::MaxDatagramSize);
    std::size_t received;
    sf::IpAddress sender;
    unsigned short senderPort;
    sf::SocketSelector selector;
    selector.add(recvSocket);

    while (running)
    {
        // Wakes at once for a command; the timeout only lets stop() end the loop.
        if (!selector.wait(sf::milliseconds(50)))
            continue;

        const auto status = recvSocket.receive(buffer.data(), buffer.size(), received, sender, senderPort);
        if (status == sf::Socket::Done)
        {
            std::string data(buffer.data(), received);
            // Trim trailing newline/whitespace
            while (!data.empty() && (data.back() == '\n' || data.back() == '\r' || data.back() == ' '))
                data.pop_back();

            if (!data.empty())
            {
                {
                    std::lock_guard<std::mutex> lock(queueMutex);
                    queue.push_back({std::move(data), sender, senderPort});
                }
                queueFilled.notify_one();
            }
        }
        else if (status == sf::Socket::Error)
        {
            diag::warn("UDP", "UDP listener stopped", "Socket error");
            break;
        }
        // Disconnected: Windows reports that an earlier reply reached nobody. Keep listening.
    }
}

void UdpCommandServer::sendReply(const sf::IpAddress& addr, unsigned short port, const std::string& msg)
{
    if (msg.size() <= sf::UdpSocket::MaxDatagramSize)
    {
        if (sendSocket.send(msg.data(), msg.size(), addr, port) != sf::Socket::Done)
            diag::warn("UDP", "Could not send reply");
        return;
    }

    // Too long for one packet: hand it over in a file.
    std::error_code ec;
    const auto path = std::filesystem::temp_directory_path(ec)
        / ("gravity-simulator-reply-" + std::to_string(this->port) + ".txt");
    std::ofstream out(path, std::ios::trunc | std::ios::binary);
    out << msg;
    out.close();
    const std::string reply = ec || !out
        ? "ERR reply of " + std::to_string(msg.size()) + " bytes could not be written to a file"
        : "FILE " + std::to_string(msg.size()) + " " + path.string();
    sendSocket.send(reply.data(), reply.size(), addr, port);
}

bool UdpCommandServer::processCommands(Space& space, sf::View& view, sf::RenderWindow& window, tgui::Gui& gui)
{
    std::vector<UdpCommand> local;
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        local.swap(queue);
    }
    if (!local.empty())
        lastCommand = std::chrono::steady_clock::now();
    for (const auto& command : local)
    {
        // One command per line; the answers come back in the same order.
        Packet packet{command.sender, command.senderPort, {}};
        std::istringstream packetStream(command.data);
        for (std::string line; std::getline(packetStream, line); )
        {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) packet.lines.push_back(line);
        }
        packets.push_back(std::move(packet));
    }

    // Mouse and key commands take several drawn frames. What follows them waits.
    if (packets.empty() || input::isBusy())
        return false;

    while (!packets.empty())
    {
        Packet& packet = packets.front();
        const auto& lines = packet.lines;
        std::string& response = packet.response;
        bool deferred = false;
        while (packet.next < lines.size())
        {
            const size_t i = packet.next++;
            if (i > 0) response += '\n';

            std::istringstream words(lines[i]);
            std::string cmd, path;
            words >> cmd;
            if (cmd != "SHOT")
            {
                response += handleCommand(lines[i], space, view, window, gui);
                if (input::isBusy())
                    return true;
                continue;
            }

            // The rest of the line is the path, so it may contain spaces.
            std::getline(words >> std::ws, path);
            if (path.empty())
                response += "ERR missing path";
            else if (i + 1 < lines.size())
                response += "ERR SHOT must be the last command in a packet";
            else
            {
                // Some layers redraw only every third frame.
                shots.push_back({path, response, packet.sender, packet.senderPort, 4});
                deferred = true;
            }
        }
        if (!deferred && !lines.empty()) // also an empty answer, or the script waits for it
            sendReply(packet.sender, packet.senderPort, response);
        packets.pop_front();
    }

    return true;
}

void UdpCommandServer::saveShots(sf::RenderWindow& window)
{
    if (shots.empty())
        return;

    for (auto& shot : shots)
        --shot.framesLeft;
    if (std::none_of(shots.begin(), shots.end(), [](const PendingShot& s) { return s.framesLeft <= 0; }))
        return;

    const sf::Vector2u size = window.getSize();
    sf::Texture frame;
    const bool copied = frame.create(size.x, size.y);
    if (copied)
        frame.update(window);
    const sf::Image image = copied ? frame.copyToImage() : sf::Image();

    for (const auto& shot : shots)
    {
        if (shot.framesLeft > 0)
            continue;
        const bool saved = copied && image.saveToFile(shot.path);
        sendReply(shot.sender, shot.senderPort, shot.reply + (saved
            ? "OK " + std::to_string(size.x) + " " + std::to_string(size.y) + " " + shot.path
            : "ERR cannot write " + shot.path));
    }
    std::erase_if(shots, [](const PendingShot& s) { return s.framesLeft <= 0; });
}

void UdpCommandServer::waitForCommand(std::chrono::milliseconds limit)
{
    if (!shots.empty() || !packets.empty())
        return; // draw on, so the picture is taken and mouse actions are done
    std::unique_lock<std::mutex> lock(queueMutex);
    queueFilled.wait_for(lock, limit, [this] { return !queue.empty(); });
}

double UdpCommandServer::secondsSinceCommand() const
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - lastCommand).count();
}

static std::string diagnosticsText()
{
    std::string out;
    for (const auto& entry : diag::snapshot().entries)
        if (entry.level != diag::Level::Info)
            out += (out.empty() ? "" : "\n") + diag::formatEntry(entry);
    return out.empty() ? "NONE" : out;
}

static std::string bodyTypeToString(BodyType type)
{
    switch (type)
    {
        case ROCKY:       return "ROCKY";
        case TERRESTRIAL: return "TERRESTRIAL";
        case GASGIANT:    return "GASGIANT";
        case BROWNDWARF:  return "BROWNDWARF";
        case STAR:        return "STAR";
        case WHITEDWARF:  return "WHITEDWARF";
        case NEUTRONSTAR: return "NEUTRONSTAR";
        case BLACKHOLE:   return "BLACKHOLE";
        default:          return "UNKNOWN";
    }
}

static bool parseBodyType(const std::string& name, BodyType& out)
{
    if (name == "ROCKY")       { out = ROCKY; return true; }
    if (name == "TERRESTRIAL") { out = TERRESTRIAL; return true; }
    if (name == "GASGIANT")    { out = GASGIANT; return true; }
    if (name == "BROWNDWARF")  { out = BROWNDWARF; return true; }
    if (name == "STAR")        { out = STAR; return true; }
    if (name == "WHITEDWARF")  { out = WHITEDWARF; return true; }
    if (name == "NEUTRONSTAR") { out = NEUTRONSTAR; return true; }
    if (name == "BLACKHOLE")   { out = BLACKHOLE; return true; }
    return false;
}

static bool parseSubType(const std::string& name, StellarSubType& out)
{
    if (name == "PULSAR")   { out = PULSAR; return true; }
    if (name == "MAGNETAR") { out = MAGNETAR; return true; }
    if (name == "NONE")     { out = SUBTYPE_NONE; return true; }
    return false;
}

// Trailing "[seconds] [ease]" arguments of the CAM moves.
static bool parseCameraTiming(std::istringstream& iss, double& seconds, CameraEase& ease)
{
    seconds = 2.0;
    ease = CameraEase::SMOOTH;

    std::string token;
    if (!(iss >> token)) return true;
    std::istringstream number(token);
    if (!(number >> seconds) || !number.eof() || !std::isfinite(seconds) || seconds < 0.0 || seconds > 3600.0)
        return false;

    if (!(iss >> token)) return true;
    if (token == "SMOOTH") ease = CameraEase::SMOOTH;
    else if (token == "LINEAR") ease = CameraEase::LINEAR;
    else if (token == "IN") ease = CameraEase::IN;
    else if (token == "OUT") ease = CameraEase::OUT;
    else return false;
    return !(iss >> token);
}

// COMPOSE <id> <class name>  or  COMPOSE <id> rock=60 iron=40 [co2=95 n2=5] [core=5500 luck=0.9] [life_ocean=1.5 life_form=carbon]
// Ingredients are shares and replace the old ones together; so do gases (kPa), and life in all places. Life without a
// form has the one that suits the world.
static std::string composeCommand(std::istringstream& iss, Space& space)
{
    int id;
    if (!(iss >> id)) return "ERR invalid args";
    Planet* body = space.findPlanetPtr(id);
    if (!body) return "ERR not found";
    if (body->isCompactRemnant()) return "ERR remnants have no composition";

    std::string text;
    std::getline(iss >> std::ws, text);
    PlanetState planet = body->getPlanet();
    if (const auto named = classFromName(text))
    {
        PlanetRules::makeOf(planet, *named);
        body->remake(planet);
        return std::string("OK ") + className(body->getWorldClass());
    }

    Composition parts;
    std::array<double, PLACES> life{};
    std::optional<Form> form;
    bool newBody = false, newAir = false, newLife = false, any = false;
    std::istringstream words(text);
    for (std::string word; words >> word; any = true)
    {
        const size_t equals = word.find('=');
        const std::string name = word.substr(0, equals);
        std::istringstream number(equals == std::string::npos ? "" : word.substr(equals + 1));
        double amount;
        if (name == "life_form" && equals != std::string::npos)
        {
            const auto found = std::find(PlanetRules::FORM_NAMES.begin(), PlanetRules::FORM_NAMES.end(), word.substr(equals + 1));
            if (found == PlanetRules::FORM_NAMES.end()) return "ERR unknown form of life " + word;
            form = static_cast<Form>(found - PlanetRules::FORM_NAMES.begin());
            continue;
        }
        if (!(number >> amount) || !number.eof() || !std::isfinite(amount) || amount < 0.0)
            return "ERR expected a class name or name=amount, not " + word;
        const auto indexIn = [&name](const auto& names, const std::string& prefix) {
            for (size_t i = 0; i < names.size(); ++i)
                if (prefix + names[i] == name) return static_cast<int>(i);
            return -1;
        };
        if (const int part = indexIn(Composition::PART_NAMES, ""); part >= 0) parts.body[part] = amount, newBody = true;
        else if (const int gas = indexIn(Composition::AIR_NAMES, ""); gas >= 0) parts.air[gas] = amount, newAir = true;
        else if (const int place = indexIn(PlanetRules::PLACE_NAMES, "life_"); place >= 0) life[place] = std::min(amount, 3.0), newLife = true;
        else if (name == "core") planet.core = amount;
        else if (name == "luck") planet.luck = std::min(amount, 1.0);
        else if (name == "life_light") planet.light = amount;
        else return "ERR unknown ingredient " + name;
    }
    if (!any) return "ERR nothing given";
    if (newBody && !parts.known()) return "ERR no ingredients";
    if (newBody)
    {
        parts.normalize();
        planet.made.body = parts.body;
    }
    if (newAir) planet.made.air = parts.air;
    if (newLife)
    {
        planet.life = life;
        planet.form = PlanetRules::formOf(planet);
        if (planet.light <= 0.0) planet.light = body->getStarlight();
    }
    if (form) planet.form = *form;
    body->remake(planet);
    return std::string("OK ") + className(body->getWorldClass());
}

static std::string handleCameraCommand(std::istringstream& iss, Space& space, const sf::View& view)
{
    const std::string timingError = "ERR expected [seconds 0..3600] [SMOOTH|LINEAR|IN|OUT]";
    const auto validWidth = [](double w) { return std::isfinite(w) && w >= 1.0 && w <= 1e7; };
    const auto validCoord = [](double v) { return std::isfinite(v) && std::abs(v) <= 1e9; };

    CameraDirector& camera = space.camera_director;
    double seconds;
    CameraEase ease;
    std::string action;

    if (!(iss >> action))
    {
        std::ostringstream out;
        out.precision(9);
        out << view.getCenter().x << " " << view.getCenter().y << " "
            << view.getSize().x << " " << view.getSize().y << " " << camera.status();
        return out.str();
    }
    if (action == "PAN" || action == "TO")
    {
        double x, y, w = 0.0;
        if (!(iss >> x >> y) || !validCoord(x) || !validCoord(y)) return "ERR invalid position";
        std::optional<double> width;
        if (action == "TO")
        {
            if (!(iss >> w) || !validWidth(w)) return "ERR width range 1..1e7";
            width = w;
        }
        if (!parseCameraTiming(iss, seconds, ease)) return timingError;
        CameraDirector::Target target;
        target.point = { static_cast<float>(x), static_cast<float>(y) };
        camera.moveTo(space, view, target, width, seconds, ease);
        return "OK";
    }
    if (action == "ZOOM")
    {
        double w;
        if (!(iss >> w) || !validWidth(w)) return "ERR width range 1..1e7";
        if (!parseCameraTiming(iss, seconds, ease)) return timingError;
        camera.zoomTo(space, view, w, seconds, ease);
        return "OK";
    }
    if (action == "FOLLOW")
    {
        // FOLLOW <id|SHIP> [width, 0 = keep] [seconds] [ease]
        std::string who;
        if (!(iss >> who)) return "ERR missing id";
        CameraDirector::Target target;
        if (who == "SHIP")
        {
            target.kind = CameraDirector::Target::SHIP;
            if (!space.shipExists()) return "ERR not found";
        }
        else
        {
            std::istringstream number(who);
            if (!(number >> target.id) || !number.eof()) return "ERR invalid id";
            target.kind = CameraDirector::Target::BODY;
            if (!space.findPlanetPtr(target.id)) return "ERR not found";
        }
        std::optional<double> width;
        std::string token;
        if (iss >> token)
        {
            double w;
            std::istringstream number(token);
            if (!(number >> w) || !number.eof() || (w != 0.0 && !validWidth(w))) return "ERR width range 1..1e7, or 0 to keep";
            if (w != 0.0) width = w;
        }
        if (!parseCameraTiming(iss, seconds, ease)) return timingError;
        camera.moveTo(space, view, target, width, seconds, ease);
        return "OK";
    }
    if (action == "ANCHOR")
    {
        float fx, fy;
        if (!(iss >> fx >> fy) || !(fx >= 0.f && fx <= 1.f && fy >= 0.f && fy <= 1.f)) return "ERR range 0..1";
        camera.setAnchor({ fx, fy });
        return "OK";
    }
    if (action == "STOP")
    {
        camera.stop();
        return "OK";
    }
    return "ERR unknown camera action";
}

std::string UdpCommandServer::handleCommand(const std::string& line, Space& space, sf::View& view, sf::RenderWindow& window, tgui::Gui& gui)
{
    const simrng::StreamScope random(simrng::Stream::Simulation);
    std::istringstream iss(line);
    std::string cmd;
    iss >> cmd;

    if (cmd == "PING")
    {
        return "PONG";
    }
    else if (cmd == "QUIT")
    {
        window.close();
        return "OK";
    }
    else if (cmd == "MOUSE" || cmd == "KEYDOWN" || cmd == "KEYUP" || cmd == "KEYTAP" || cmd == "UI")
    {
        // Never in a normal game: nothing may take over the user's session.
        if (!testmode::isEnabled())
            return "ERR only in --test";
        {
            if (cmd != "UI")
                return uicontrol::inputCommand(cmd, iss);
            space.updateSpeedButtons(); // an earlier line of this packet may have changed what is lit
            return uicontrol::uiCommand(iss, gui, space.config.show_gui);
        }
    }
    else if (cmd == "WINDOW") // as when the player drags its edge
    {
        if (!testmode::isEnabled())
            return "ERR only in --test";
        unsigned int width, height;
        if (!(iss >> width >> height) || width < 100 || height < 100 || width > 8000 || height > 8000)
            return "ERR expected a width and a height of 100 to 8000";
        window.setSize({ width, height });
        input::queueResize({ width, height });
        return "OK";
    }
    else if (cmd == "METRICS")
    {
        return space.metricsJson();
    }
    else if (cmd == "OBJECT")
    {
        int id;
        if (!(iss >> id))
            return "ERR invalid args";
        const Planet* p = space.findPlanetPtr(id);
        return p ? space.objectJson(*p) : "ERR not found";
    }
    else if (cmd == "LAGRANGE")
    {
        return space.lagrangeJson();
    }
    else if (cmd == "HISTORY")
    {
        int since = 0;
        iss >> since;
        return space.historyJson(since);
    }
    else if (cmd == "ERRORS")
    {
        return diagnosticsText();
    }
    else if (cmd == "ADD")
    {
        double x, y, xv, yv, mass;
        if (!(iss >> x >> y >> xv >> yv >> mass))
            return "ERR invalid args";

        Planet p(mass, x, y, xv, yv);

        // Optional type override: ADD <x> <y> <xv> <yv> <mass> [TYPE]
        bool solid = false;
        std::string typeName;
        if (iss >> typeName)
        {
            BodyType type;
            if (!parseBodyType(typeName, type))
                return "ERR unknown type";
            p.setType(type);
            solid = type <= TERRESTRIAL && mass >= TERRESTRIALLIMIT;
            if (solid) // the mass alone would make it a giant or a star: it is made of what such worlds are made of
            {
                p.setFuel(0.0);
                p.setTemp(0.0);
            }
            else
                p.updateRadiAndType();
            // Force-seed remnant temperatures: masses that initially classify as
            // STAR/BROWNDWARF already have a non-zero temperature, which the
            // conditional (<1 K) initialization would leave unchanged.
            p.initializeRemnantTemperature(true);

            // Optional subtype: ADD <x> <y> <xv> <yv> <mass> <TYPE> [SUBTYPE]
            std::string subTypeName;
            if (iss >> subTypeName)
            {
                StellarSubType st;
                if (!parseSubType(subTypeName, st))
                    return "ERR unknown subtype";
                p.setSubType(st);
            }
        }

        int id = space.addPlanet(std::move(p));
        if (Planet* added = solid ? space.findPlanetPtr(id) : nullptr)
            added->remake(added->getPlanet());
        return "OK " + std::to_string(id);
    }
    else if (cmd == "COMPOSE")
    {
        return composeCommand(iss, space);
    }
    else if (cmd == "REMOVE")
    {
        int id;
        if (!(iss >> id))
            return "ERR invalid args";

        Planet* p = space.findPlanetPtr(id);
        if (!p)
            return "ERR not found";

        space.removePlanet(id);
        return "OK";
    }
    else if (cmd == "PAUSE")
    {
        space.config.paused = true;
        return "OK";
    }
    else if (cmd == "UNPAUSE")
    {
        space.config.paused = false;
        return "OK";
    }
    else if (cmd == "TOGGLE_PAUSE")
    {
        space.config.paused = !space.config.paused;
        return space.config.paused ? "OK paused" : "OK running";
    }
    else if (cmd == "TIMESTEP")
    {
        float val;
        if (!(iss >> val))
            return "ERR invalid args";

        space.config.timestep_slider_value = val;
        return "OK";
    }
    else if (cmd == "RESET")
    {
        space.full_reset(view, window);
        return "OK";
    }
    else if (cmd == "KEY")
    {
        std::string keyName;
        if (!(iss >> keyName))
            return "ERR invalid args";

        sf::Keyboard::Key key = input::keyFromName(keyName);
        if (key == sf::Keyboard::Unknown)
            return "ERR unknown key";

        sf::Event event;
        event.type = sf::Event::KeyReleased;
        event.key.code = key;
        event.key.alt = false;
        event.key.control = false;
        event.key.shift = false;
        event.key.system = false;
        space.hotkeys(event, view, window);
        return "OK";
    }
    else if (cmd == "STEP")
    {
        long long n;
        if (!(iss >> n)) return "ERR invalid args";
        if (n < 1 || n > 100000) return "ERR n out of range (1..100000)";
        float dt = space.config.timestep_slider_value;
        if (!(dt > 0.0f)) return "ERR timestep is 0; SET timestep first";
        space.step(static_cast<int>(n), dt);
        return "OK " + std::to_string(space.get_iteration());
    }
    else if (cmd == "SEED")
    {
        unsigned long long s;
        if (!(iss >> s) || s > 0xFFFFFFFFull) return "ERR invalid seed";
        space.config.rng_seed = static_cast<uint32_t>(s);
        simrng::seed(static_cast<uint32_t>(s));
        return "OK";
    }
    else if (cmd == "DUMP")
    {
        std::string path;
        iss >> path;
        std::string json = space.dumpState(&view);
        if (path.empty()) return json;
        std::ofstream out(path, std::ios::trunc);
        if (!out)
        {
            diag::info("UDP", "DUMP failed: cannot write " + path);
            return "ERR cannot write " + path;
        }
        out << json;
        return "OK " + path + " " + std::to_string(json.size()) + " " + std::to_string(space.getPlanets().size());
    }
    else if (cmd == "LOAD")
    {
        std::string path;
        if (!(iss >> path)) return "ERR missing path";
        std::ifstream in(path);
        if (!in)
        {
            diag::info("UDP", "LOAD failed: cannot read " + path);
            return "ERR cannot read " + path;
        }
        std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::string err;
        if (!space.loadState(json, &view, err))
        {
            diag::info("UDP", "LOAD failed: " + err, path);
            return "ERR " + err;
        }
        return "OK " + std::to_string(space.getPlanets().size());
    }
    else if (cmd == "SCENARIO")
    {
        std::string name;
        std::getline(iss >> std::ws, name);
        if (name == "FOLDER") // of the player's own scenarios
        {
            const auto folder = playerScenarioFolder().u8string();
            return std::string(folder.begin(), folder.end());
        }
        if (name.starts_with("SAVE "))
        {
            const bool replace = name.starts_with("SAVE REPLACE ");
            std::string err;
            return space.saveScenario(name.substr(replace ? 13 : 5), "", view, replace, err) == Space::ScenarioSave::Saved
                ? "OK" : "ERR " + err;
        }
        const std::vector<Scenario> scenarios = readScenarios();
        if (name == "LIST")
            return scenarioListJson(scenarios);
        const Scenario* scenario = findScenario(scenarios, name);
        if (!scenario)
            return "ERR no such scenario";
        std::string err;
        return space.startScenario(*scenario, view, err)
            ? "OK " + std::to_string(space.getPlanets().size()) : "ERR " + err;
    }
    else if (cmd == "CAM")
    {
        return handleCameraCommand(iss, space, view);
    }
    else if (cmd == "EVENTS")
    {
        return space.lifeEventsText();
    }
    else if (cmd == "GET_OBJECT")
    {
        int id;
        if (!(iss >> id))
            return "ERR invalid args";

        Planet* p = space.findPlanetPtr(id);
        if (!p)
            return "ERR not found";

        std::ostringstream out;
        out << p->getId() << " "
            << p->getx() << " " << p->gety() << " "
            << p->getxv() << " " << p->getyv() << " "
            << p->getMass() << " " << p->getRadius() << " "
            << bodyTypeToString(p->getType()) << " "
            << p->getTemp();
        return out.str();
    }
    else if (cmd == "LIST")
    {
        std::ostringstream out;
        const auto& planets = space.getPlanets();
        for (size_t i = 0; i < planets.size(); i++)
        {
            if (i > 0) out << " ";
            out << planets[i].getId();
        }
        return out.str();
    }
    else if (cmd == "COUNT")
    {
        return std::to_string(space.getPlanets().size());
    }
    else if (cmd == "STATE")
    {
        std::ostringstream out;
        out << (space.config.paused ? "paused" : "running") << " "
            << space.config.timestep_slider_value << " "
            << space.getPlanets().size() << " "
            << space.get_iteration();
        return out.str();
    }
    else if (cmd == "SET")
    {
        std::string key;
        if (!(iss >> key))
            return "ERR missing key";

        auto& c = space.config;
        if (key == "gravity") { int v; if (!(iss >> v)) return "ERR missing value"; c.gravity_enabled = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "heat") { int v; if (!(iss >> v)) return "ERR missing value"; c.heat_enabled = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "clouds" && testmode::isEnabled()) { int v; if (!(iss >> v)) return "ERR missing value"; testmode::showClouds(v != 0); return "OK"; }
        if (key == "bloom") { int v; if (!(iss >> v)) return "ERR missing value"; c.bloom_enabled = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "gui") { int v; if (!(iss >> v)) return "ERR missing value"; c.show_gui = (v != 0); return "OK"; }
        if (key == "system_insight") { int v; if (!(iss >> v)) return "ERR missing value"; c.system_insight = (v != 0); return "OK"; }
        if (key == "autobound") { int v; if (!(iss >> v)) return "ERR missing value"; c.autobound = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "fuel_burn") { double v; if (!(iss >> v)) return "ERR missing value"; c.fuel_burn_rate = std::clamp(v, 0.0, FUEL_BURN_MAX); space.saveOptions(); return "OK"; }
        if (key == "life_rate") { double v; if (!(iss >> v)) return "ERR missing value"; c.life_rate = std::clamp(v, 0.0, LIFE_RATE_MAX); space.saveOptions(); return "OK"; }
        if (key == "autobound_size") { double v; if (!(iss >> v)) return "ERR missing value"; c.autobound_size = autoboundSize(v); space.saveOptions(); return "OK"; }
        if (key == "layer_gravity") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_gravity = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "layer_temp" || key == "layer_temperature") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_temperature = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "layer_gravity_vectors" || key == "layer_grav_vectors") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_gravity_vectors = (v != 0); space.saveOptions(); return "OK"; }
        // "layer_life" is canonical; "render_life" is the legacy alias for the same toggle.
        if (key == "layer_life" || key == "render_life") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_life = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "viz_density") { int v; if (!(iss >> v) || v < VIZ_DENSITY_MIN || v > VIZ_DENSITY_MAX) return "ERR range 0..100"; c.viz_density = v; space.saveOptions(); return "OK"; }
        if (key == "layer_trails") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_trails = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "layer_habitability") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_habitability = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "layer_orbit") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_orbit = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "layer_roche") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_roche = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "layer_lagrange") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_lagrange = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "temperature_unit") { int v; if (!(iss >> v) || v < 0 || v > 2) return "ERR range 0..2"; c.temperature_unit = v; space.saveOptions(); return "OK"; }
        if (key == "max_particles") { int v; if (!(iss >> v) || v < MAX_PARTICLES_MIN || v > MAX_PARTICLES_MAX) return "ERR range 0..20000"; c.max_particles = v; space.saveOptions(); return "OK"; }
        if (key == "timestep") { float v; if (!(iss >> v)) return "ERR missing value"; c.timestep_slider_value = v; return "OK"; }
        if (key == "paused") { int v; if (!(iss >> v)) return "ERR missing value"; c.paused = (v != 0); return "OK"; }
        if (key == "seed") { unsigned long long s; if (!(iss >> s) || s > 0xFFFFFFFFull) return "ERR invalid value"; c.rng_seed = static_cast<uint32_t>(s); simrng::seed(static_cast<uint32_t>(s)); return "OK"; }
        if (key == "pred_bodies") { int v; if (!(iss >> v) || v < 1 || v > 200) return "ERR range 1..200"; c.predictor_max_bodies = v; space.saveOptions(); return "OK"; }
        if (key == "pred_mass_ratio") { double v; if (!(iss >> v) || v < 0.0 || v > 0.5) return "ERR range 0..0.5"; c.predictor_mass_ratio = v; space.saveOptions(); return "OK"; }
        if (key == "pred_corridor") { double v; if (!(iss >> v) || v < 0.0 || v > 10.0) return "ERR range 0..10"; c.predictor_corridor_factor = v; space.saveOptions(); return "OK"; }
        if (key == "show_console") { int v; if (!(iss >> v)) return "ERR missing value"; c.show_console = (v != 0); space.saveOptions(); return "OK"; }

        return "ERR unknown setting";
    }
    else if (cmd == "GET")
    {
        std::string key;
        if (!(iss >> key))
            return "ERR missing key";

        const auto& c = space.config;
        if (key == "gravity") return std::to_string(c.gravity_enabled ? 1 : 0);
        if (key == "heat") return std::to_string(c.heat_enabled ? 1 : 0);
        if (key == "bloom") return std::to_string(c.bloom_enabled ? 1 : 0);
        if (key == "gui") return std::to_string(c.show_gui ? 1 : 0);
        if (key == "system_insight") return std::to_string(c.system_insight ? 1 : 0);
        if (key == "autobound") return std::to_string(c.autobound ? 1 : 0);
        if (key == "autobound_size") return std::to_string(c.autobound_size);
        if (key == "life_rate") { std::ostringstream out; out << c.life_rate; return out.str(); }
        if (key == "fuel_burn") { std::ostringstream out; out << c.fuel_burn_rate; return out.str(); }
        if (key == "layer_gravity") return std::to_string(c.layer_gravity ? 1 : 0);
        if (key == "layer_temp" || key == "layer_temperature") return std::to_string(c.layer_temperature ? 1 : 0);
        if (key == "layer_gravity_vectors" || key == "layer_grav_vectors") return std::to_string(c.layer_gravity_vectors ? 1 : 0);
        if (key == "layer_life" || key == "render_life") return std::to_string(c.layer_life ? 1 : 0);
        if (key == "viz_density") return std::to_string(c.viz_density);
        if (key == "layer_trails") return std::to_string(c.layer_trails ? 1 : 0);
        if (key == "layer_habitability") return std::to_string(c.layer_habitability ? 1 : 0);
        if (key == "layer_orbit") return std::to_string(c.layer_orbit ? 1 : 0);
        if (key == "layer_roche") return std::to_string(c.layer_roche ? 1 : 0);
        if (key == "layer_lagrange") return std::to_string(c.layer_lagrange ? 1 : 0);
        if (key == "temperature_unit") return std::to_string(c.temperature_unit);
        if (key == "max_particles") return std::to_string(c.max_particles);
        if (key == "timestep") { std::ostringstream out; out << c.timestep_slider_value; return out.str(); }
        if (key == "paused") return std::to_string(c.paused ? 1 : 0);
        if (key == "seed") return std::to_string(c.rng_seed);
        if (key == "pred_bodies") return std::to_string(c.predictor_max_bodies);
        if (key == "pred_mass_ratio") { std::ostringstream out; out << c.predictor_mass_ratio; return out.str(); }
        if (key == "pred_corridor") { std::ostringstream out; out << c.predictor_corridor_factor; return out.str(); }
        if (key == "show_console") return std::to_string(c.show_console ? 1 : 0);

        return "ERR unknown setting";
    }

    return "ERR unknown command";
}
