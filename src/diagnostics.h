#pragma once

#include <chrono>
#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

#include <SFML/Graphics/Font.hpp>

// Thread-safe program-level diagnostics logger.
// Core has no TGUI dependency so it can be used from any thread and before the
// GUI exists (startup, launcher, UDP listener thread).
namespace diag
{
	enum class Level
	{
		Info,
		Warning,
		Error
	};

	struct Entry
	{
		uint64_t id{ 0 };
		Level level{ Level::Info };
		std::string source;
		std::string message;
		std::string detail;
		std::time_t time{ 0 };
		int millis{ 0 };
		int count{ 1 };
		bool unseen{ false };
		std::chrono::steady_clock::time_point stamp;
		std::chrono::steady_clock::time_point lastLog;
	};

	// New warning/error alert queued for the in-game toast UI (not persisted).
	struct Alert
	{
		uint64_t entryId{ 0 };
		Level level{ Level::Info };
		std::string source;
		std::string message;
		std::string detail;
	};

	struct Snapshot
	{
		std::vector<Entry> entries; // oldest first
		uint64_t revision{ 0 };
	};

	// Initializes the logger and installs the sf::err() capture tee.
	// Diagnostics are kept in memory only (no log file). Safe to call multiple times.
	void init();
	void shutdown();
	void flush();

	void log(Level level, const std::string& source, const std::string& message, const std::string& detail = {});

	inline void info(const std::string& source, const std::string& message, const std::string& detail = {})
	{
		log(Level::Info, source, message, detail);
	}
	inline void warn(const std::string& source, const std::string& message, const std::string& detail = {})
	{
		log(Level::Warning, source, message, detail);
	}
	inline void error(const std::string& source, const std::string& message, const std::string& detail = {})
	{
		log(Level::Error, source, message, detail);
	}

	uint64_t revision();
	uint64_t alertRevision();
	Snapshot snapshot();
	std::vector<Alert> takeAlerts();
	int unseenCount();
	void markAllSeen();
	void clear();

	// Formats all entries newest-first (used by the Diagnostics window / Copy).
	std::string formatAll();
	std::string formatEntry(const Entry& entry);
	std::string levelName(Level level);

	// Replays recent log lines to the currently attached console.
	void replayToConsole();

	// Shows a Windows message box (used for fatal startup errors when no
	// render window exists yet). Non-Windows: writes to stderr.
	void fatalMessageBox(const std::string& title, const std::string& text);

	// Resolves a runtime resource path against the executable directory (and
	// standard install/build layouts), falling back to the path as given.
	std::string resolveResourcePath(const std::string& relativePath);

	// Loads a font file (resolved via resolveResourcePath), logging a
	// deduplicated warning on failure.
	bool loadAppFont(sf::Font& font, const std::string& path = "sansation.ttf");
}
