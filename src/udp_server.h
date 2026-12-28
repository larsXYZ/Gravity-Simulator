#pragma once

#include <SFML/Network.hpp>
#include <SFML/Graphics.hpp>
#include <TGUI/TGUI.hpp>
#include <TGUI/Backend/SFML-Graphics.hpp>
#include <deque>
#include <string>
#include <vector>
#include <mutex>
#include <thread>
#include <atomic>
#include <condition_variable>
#include <chrono>

class Space;

struct UdpCommand {
    std::string data;
    sf::IpAddress sender;
    unsigned short senderPort;
};

class UdpCommandServer {
    unsigned short port;
    sf::UdpSocket recvSocket;
    sf::UdpSocket sendSocket;
    std::vector<UdpCommand> queue;
    std::mutex queueMutex;
    std::condition_variable queueFilled;
    std::thread listenerThread;
    std::atomic<bool> running{false};
    std::chrono::steady_clock::time_point lastCommand{std::chrono::steady_clock::now()};

    // Commands being done, in order of arrival.
    struct Packet {
        sf::IpAddress sender;
        unsigned short senderPort;
        std::vector<std::string> lines;
        size_t next{0};
        std::string response;
    };
    std::deque<Packet> packets;

    // SHOT is answered once the picture is written, a few drawn frames later.
    struct PendingShot {
        std::string path;
        std::string reply; // answers to the commands before SHOT in the same packet
        sf::IpAddress sender;
        unsigned short senderPort;
        int framesLeft;
    };
    std::vector<PendingShot> shots;

    void listenerLoop();
    void sendReply(const sf::IpAddress& addr, unsigned short port, const std::string& msg);
    std::string handleCommand(const std::string& line, Space& space, sf::View& view, sf::RenderWindow& window, tgui::Gui& gui);

public:
    explicit UdpCommandServer(unsigned short port);
    ~UdpCommandServer();

    bool start();
    unsigned short getPort() const { return port; }
    void stop();
    bool processCommands(Space& space, sf::View& view, sf::RenderWindow& window, tgui::Gui& gui);
    // Call when the frame is fully drawn, before display().
    void saveShots(sf::RenderWindow& window);
    // Returns as soon as a command arrives, or after the given time.
    void waitForCommand(std::chrono::milliseconds limit);
    double secondsSinceCommand() const;
};
