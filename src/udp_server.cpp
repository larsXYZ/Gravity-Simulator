#include "udp_server.h"
#include "space.h"
#include "rng.h"
#include "diagnostics.h"
#include <sstream>
#include <iostream>
#include <fstream>
#include <cmath>
#include <optional>

UdpCommandServer::UdpCommandServer(unsigned short port) : port(port) {}

UdpCommandServer::~UdpCommandServer()
{
    stop();
}

bool UdpCommandServer::start()
{
    recvSocket.setBlocking(false);
    if (recvSocket.bind(port) != sf::Socket::Done)
    {
        diag::error("UDP", "Failed to bind UDP port " + std::to_string(port), "Port may already be in use");
        return false;
    }

    running = true;
    listenerThread = std::thread(&UdpCommandServer::listenerLoop, this);
    diag::info("UDP", "Listening on port " + std::to_string(port));
    return true;
}

void UdpCommandServer::stop()
{
    running = false;
    recvSocket.unbind();
    if (listenerThread.joinable())
        listenerThread.join();
}

void UdpCommandServer::listenerLoop()
{
    recvSocket.setBlocking(true);
    char buffer[4096];
    std::size_t received;
    sf::IpAddress sender;
    unsigned short senderPort;

    while (running)
    {
        // Use non-blocking with a short timeout approach:
        // setBlocking(true) would block forever on shutdown, so use non-blocking + sleep
        recvSocket.setBlocking(false);
        auto status = recvSocket.receive(buffer, sizeof(buffer) - 1, received, sender, senderPort);

        if (status == sf::Socket::Done)
        {
            buffer[received] = '\0';
            std::string data(buffer, received);
            // Trim trailing newline/whitespace
            while (!data.empty() && (data.back() == '\n' || data.back() == '\r' || data.back() == ' '))
                data.pop_back();

            if (!data.empty())
            {
                std::lock_guard<std::mutex> lock(queueMutex);
                queue.push_back({std::move(data), sender, senderPort});
            }
        }
        else if (status == sf::Socket::NotReady)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        else
        {
            // Error or disconnected — exit loop. Only warn if this was not an
            // intentional stop() (which sets running=false and unbinds).
            if (running)
                diag::warn("UDP", "UDP listener stopped", "Socket error");
            break;
        }
    }
}

void UdpCommandServer::sendReply(const sf::IpAddress& addr, unsigned short port, const std::string& msg)
{
    sendSocket.send(msg.c_str(), msg.size(), addr, port);
}

bool UdpCommandServer::processCommands(Space& space, sf::View& view, sf::RenderWindow& window)
{
    std::vector<UdpCommand> local;
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        local.swap(queue);
    }

    for (auto& cmd : local)
    {
        std::string response = handleCommand(cmd.data, space, view, window);
        if (!response.empty())
            sendReply(cmd.sender, cmd.senderPort, response);
    }

    return !local.empty();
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

static sf::Keyboard::Key parseKeyName(const std::string& name)
{
    if (name == "P") return sf::Keyboard::P;
    if (name == "R") return sf::Keyboard::R;
    if (name == "N") return sf::Keyboard::N;
    if (name == "O") return sf::Keyboard::O;
    if (name == "A") return sf::Keyboard::A;
    if (name == "D") return sf::Keyboard::D;
    if (name == "C") return sf::Keyboard::C;
    if (name == "G") return sf::Keyboard::G;
    if (name == "S") return sf::Keyboard::S;
    if (name == "Q") return sf::Keyboard::Q;
    if (name == "I") return sf::Keyboard::I;
    if (name == "F") return sf::Keyboard::F;
    if (name == "B") return sf::Keyboard::B;
    if (name == "COMMA") return sf::Keyboard::Comma;
    if (name == "PERIOD") return sf::Keyboard::Period;
    if (name == "F1") return sf::Keyboard::F1;
    if (name == "F2") return sf::Keyboard::F2;
    if (name == "F3") return sf::Keyboard::F3;
    if (name == "F4") return sf::Keyboard::F4;
    if (name == "F5") return sf::Keyboard::F5;
    if (name == "F6") return sf::Keyboard::F6;
    if (name == "F7") return sf::Keyboard::F7;
    if (name == "F8") return sf::Keyboard::F8;
    if (name == "F9") return sf::Keyboard::F9;
    if (name == "F10") return sf::Keyboard::F10;
    return sf::Keyboard::Unknown;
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

std::string UdpCommandServer::handleCommand(const std::string& line, Space& space, sf::View& view, sf::RenderWindow& window)
{
    std::istringstream iss(line);
    std::string cmd;
    iss >> cmd;

    if (cmd == "PING")
    {
        return "PONG";
    }
    else if (cmd == "ADD")
    {
        double x, y, xv, yv, mass;
        if (!(iss >> x >> y >> xv >> yv >> mass))
            return "ERR invalid args";

        Planet p(mass, x, y, xv, yv);

        // Optional type override: ADD <x> <y> <xv> <yv> <mass> [TYPE]
        std::string typeName;
        if (iss >> typeName)
        {
            BodyType type;
            if (!parseBodyType(typeName, type))
                return "ERR unknown type";
            p.setType(type);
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
        return "OK " + std::to_string(id);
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

        sf::Keyboard::Key key = parseKeyName(keyName);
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
        if (key == "bloom") { int v; if (!(iss >> v)) return "ERR missing value"; c.bloom_enabled = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "gui") { int v; if (!(iss >> v)) return "ERR missing value"; c.show_gui = (v != 0); return "OK"; }
        if (key == "system_insight") { int v; if (!(iss >> v)) return "ERR missing value"; c.system_insight = (v != 0); return "OK"; }
        if (key == "autobound") { int v; if (!(iss >> v)) return "ERR missing value"; c.autobound = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "fuel_burn") { double v; if (!(iss >> v)) return "ERR missing value"; c.fuel_burn_rate = v; space.saveOptions(); return "OK"; }
        if (key == "layer_gravity") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_gravity = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "layer_temp" || key == "layer_temperature") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_temperature = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "layer_gravity_vectors" || key == "layer_grav_vectors") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_gravity_vectors = (v != 0); space.saveOptions(); return "OK"; }
        // "layer_life" is canonical; "render_life" is the legacy alias for the same toggle.
        if (key == "layer_life" || key == "render_life") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_life = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "viz_density") { int v; if (!(iss >> v) || v < VIZ_DENSITY_MIN || v > VIZ_DENSITY_MAX) return "ERR range 0..100"; c.viz_density = v; space.saveOptions(); return "OK"; }
        if (key == "layer_trails") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_trails = (v != 0); space.saveOptions(); return "OK"; }
        if (key == "layer_habitability") { int v; if (!(iss >> v)) return "ERR missing value"; c.layer_habitability = (v != 0); space.saveOptions(); return "OK"; }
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
        if (key == "fuel_burn") { std::ostringstream out; out << c.fuel_burn_rate; return out.str(); }
        if (key == "layer_gravity") return std::to_string(c.layer_gravity ? 1 : 0);
        if (key == "layer_temp" || key == "layer_temperature") return std::to_string(c.layer_temperature ? 1 : 0);
        if (key == "layer_gravity_vectors" || key == "layer_grav_vectors") return std::to_string(c.layer_gravity_vectors ? 1 : 0);
        if (key == "layer_life" || key == "render_life") return std::to_string(c.layer_life ? 1 : 0);
        if (key == "viz_density") return std::to_string(c.viz_density);
        if (key == "layer_trails") return std::to_string(c.layer_trails ? 1 : 0);
        if (key == "layer_habitability") return std::to_string(c.layer_habitability ? 1 : 0);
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
