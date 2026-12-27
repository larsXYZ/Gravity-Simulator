#include "diagnostics.h"

#include <SFML/System/Err.hpp>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <streambuf>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace
{
	constexpr size_t kMaxEntries = 200;
	constexpr size_t kMaxAlerts = 16;
	constexpr size_t kDedupScan = 16;
	constexpr auto kDedupWindow = std::chrono::seconds(5);
	constexpr auto kRepeatLogInterval = std::chrono::seconds(2);

	struct State
	{
		std::mutex mutex;
		std::mutex fileMutex;
		std::deque<diag::Entry> entries;
		std::vector<diag::Alert> alerts;
		std::string logPath;
		uint64_t nextId{ 0 };
		uint64_t revision{ 0 };
		uint64_t alertRevision{ 0 };
	};

	// Intentionally leaked: never destroyed, so static destruction order can
	// never race with logging from other threads / atexit paths.
	State& state()
	{
		static State* s = new State();
		return *s;
	}

	std::atomic<bool> g_initialized{ false };
	std::atomic<bool> g_shuttingDown{ false };
	std::atomic<bool> g_teeShuttingDown{ false };
	std::atomic<uint64_t> g_revision{ 0 };
	std::atomic<uint64_t> g_alertRevision{ 0 };

	std::tm localTime(std::time_t t)
	{
		std::tm tm{};
#ifdef _WIN32
		localtime_s(&tm, &t);
#else
		localtime_r(&t, &tm);
#endif
		return tm;
	}

	std::string formatClock(std::time_t t, int millis, bool withMillis)
	{
		const std::tm tm = localTime(t);
		char buf[48];
		if (withMillis)
		{
			std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d.%03d",
				tm.tm_hour, tm.tm_min, tm.tm_sec, millis);
		}
		else
		{
			std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d",
				tm.tm_hour, tm.tm_min, tm.tm_sec);
		}
		return buf;
	}

	std::string formatDateTime(std::time_t t)
	{
		const std::tm tm = localTime(t);
		char buf[64];
		std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
			tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
			tm.tm_hour, tm.tm_min, tm.tm_sec);
		return buf;
	}

	std::string trim(const std::string& s)
	{
		size_t a = 0;
		size_t b = s.size();
		while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n'))
			++a;
		while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n'))
			--b;
		return s.substr(a, b - a);
	}

	std::string defaultLogPath(std::string& dirError)
	{
		const char* appData = std::getenv("APPDATA");
		if (appData && *appData)
		{
			std::filesystem::path dir = std::filesystem::path(appData) / "Gravity-Simulator";
			std::error_code ec;
			std::filesystem::create_directories(dir, ec);
			if (!ec)
				return (dir / "last.log").string();
			dirError = dir.string() + ": " + ec.message();
		}
		return "last.log";
	}

	bool consoleAttached()
	{
#ifdef _WIN32
		return GetConsoleWindow() != nullptr;
#else
		return true;
#endif
	}

	void writeStderrLine(const std::string& line)
	{
		if (!consoleAttached())
			return;
		std::fputs(line.c_str(), stderr);
		std::fputc('\n', stderr);
		std::fflush(stderr);
	}

	void appendLogLine(const std::string& line)
	{
		State& s = state();
		if (s.logPath.empty())
			return;
		std::lock_guard<std::mutex> lock(s.fileMutex);
		std::ofstream out(s.logPath, std::ios::app);
		if (!out)
			return; // Log file unavailable: stderr only, never recurse.
		out << line << "\n";
	}

	std::string formatLogLine(const diag::Entry& e)
	{
		std::string line = "[" + formatClock(e.time, e.millis, true) + "] [" +
			diag::levelName(e.level) + "] [" + e.source + "] " + e.message;
		if (!e.detail.empty())
			line += " | " + e.detail;
		if (e.count > 1)
			line += " (repeated x" + std::to_string(e.count) + ")";
		return line;
	}

	void writeHeader()
	{
		State& s = state();
		if (s.logPath.empty())
			return;
		const std::time_t now = std::time(nullptr);
#ifdef NDEBUG
		const char* build = "Release";
#else
		const char* build = "Debug";
#endif
		const std::string header = "=== Gravity Simulator 1.4.0 (" + std::string(build) + ") " +
			formatDateTime(now) + " ===";
		std::lock_guard<std::mutex> lock(s.fileMutex);
		std::ofstream out(s.logPath, std::ios::app);
		if (out)
			out << header << "\n";
	}

	void rotateLog(const std::string& path)
	{
		std::error_code ec;
		std::filesystem::path p(path);
		if (!std::filesystem::exists(p, ec))
			return;
		std::filesystem::path oldPath = p.parent_path() / "last.old.log";
		std::error_code rmEc;
		std::filesystem::remove(oldPath, rmEc);
		std::error_code renEc;
		std::filesystem::rename(p, oldPath, renEc);
		if (renEc)
		{
			// Rename failed (e.g. locked by another instance): start fresh.
			std::error_code truncEc;
			std::filesystem::remove(p, truncEc);
		}
	}

	diag::Level classifySfmlLine(const std::string& line)
	{
		if (line.find("Failed") != std::string::npos ||
			line.find("Impossible") != std::string::npos ||
			line.find("Could not") != std::string::npos ||
			line.find("failed") != std::string::npos)
			return diag::Level::Error;
		if (line.find("Warning") != std::string::npos ||
			line.find("switching") != std::string::npos)
			return diag::Level::Warning;
		return diag::Level::Info;
	}

	// Captures SFML's sf::err() output (shader compile errors, font/socket
	// failures, etc.). Lines are logged with source "SFML" (no toasts) and are
	// also written to stderr through the logger's own stderr sink.
	class SfErrTee : public std::streambuf
	{
	protected:
		int overflow(int c) override
		{
			if (c == traits_type::eof())
				return traits_type::not_eof(c);
			const char ch = static_cast<char>(c);
			if (ch == '\n')
				emitLine();
			else if (line_.size() < 2048)
				line_.push_back(ch);
			return c;
		}

		std::streamsize xsputn(const char* s, std::streamsize n) override
		{
			for (std::streamsize i = 0; i < n; ++i)
				overflow(static_cast<unsigned char>(s[i]));
			return n;
		}

		int sync() override
		{
			return 0;
		}

	private:
		void emitLine()
		{
			std::string line = trim(line_);
			line_.clear();
			if (line.empty() || g_teeShuttingDown.load(std::memory_order_relaxed))
				return;

			thread_local bool inEmit = false;
			if (inEmit)
				return;
			inEmit = true;
			diag::log(classifySfmlLine(line), "SFML", line);
			inEmit = false;
		}

		std::string line_;
	};

	void installSfErrTee()
	{
		static SfErrTee* tee = new SfErrTee();
		sf::err().rdbuf(tee);
	}

	void ensureInitialized()
	{
		if (!g_initialized.load(std::memory_order_acquire))
			diag::init();
	}
}

namespace diag
{
	std::string levelName(Level level)
	{
		switch (level)
		{
		case Level::Info: return "INFO";
		case Level::Warning: return "WARN";
		case Level::Error: return "ERROR";
		default: return "INFO";
		}
	}

	void init(const std::string& logPathOverride)
	{
		if (g_initialized.exchange(true, std::memory_order_acq_rel))
			return;

		g_shuttingDown.store(false, std::memory_order_relaxed);
		g_teeShuttingDown.store(false, std::memory_order_relaxed);

		std::string dirError;
		std::string path = logPathOverride.empty() ? defaultLogPath(dirError) : logPathOverride;
		{
			State& s = state();
			s.logPath = path;
		}

		rotateLog(path);
		writeHeader();
		installSfErrTee();

		if (!dirError.empty())
			warn("Config", "Could not create configuration directory", dirError);
		else
		{
			std::error_code cwdEc;
			const std::filesystem::path cwd = std::filesystem::current_path(cwdEc);
			log(Level::Info, "App", "Session started",
				cwdEc ? std::string() : "working dir: " + cwd.string());
		}
	}

	void shutdown()
	{
		g_shuttingDown.store(true, std::memory_order_relaxed);
		g_teeShuttingDown.store(true, std::memory_order_relaxed);
		flush();
	}

	void flush()
	{
		if (consoleAttached())
			std::fflush(stderr);
	}

	void log(Level level, const std::string& source, const std::string& message, const std::string& detail)
	{
		ensureInitialized();
		if (g_shuttingDown.load(std::memory_order_relaxed))
			return;

		const std::string msg = message.empty() ? std::string("(no message)") : message;
		const auto nowSteady = std::chrono::steady_clock::now();
		const auto nowSys = std::chrono::system_clock::now();
		const std::time_t nowTime = std::chrono::system_clock::to_time_t(nowSys);
		const int nowMillis = static_cast<int>(
			std::chrono::duration_cast<std::chrono::milliseconds>(nowSys.time_since_epoch()).count() % 1000);

		bool writeLog = true;
		std::string logLine;

		State& s = state();
		{
			std::lock_guard<std::mutex> lock(s.mutex);

			Entry* match = nullptr;
			size_t scanned = 0;
			for (auto it = s.entries.rbegin(); it != s.entries.rend() && scanned < kDedupScan; ++it, ++scanned)
			{
				if (it->level == level && it->source == source && it->message == msg)
				{
					match = &*it;
					break;
				}
			}

			const bool isNewestMatch = match && !s.entries.empty() && match == &s.entries.back();
			if (match && (isNewestMatch || nowSteady - match->stamp <= kDedupWindow))
			{
				match->count++;
				match->time = nowTime;
				match->millis = nowMillis;
				match->stamp = nowSteady;
				if (level != Level::Info && source != "SFML")
					match->unseen = true;
				if (match->detail.empty() && !detail.empty())
					match->detail = detail;

				writeLog = (nowSteady - match->lastLog >= kRepeatLogInterval);
				if (writeLog)
					match->lastLog = nowSteady;

				++s.revision;
				g_revision.store(s.revision, std::memory_order_release);
				if (writeLog)
					logLine = formatLogLine(*match);
			}
			else
			{
				Entry e;
				e.id = ++s.nextId;
				e.level = level;
				e.source = source;
				e.message = msg;
				e.detail = detail;
				e.time = nowTime;
				e.millis = nowMillis;
				e.count = 1;
				// SFML tee lines are low-level duplicates of explicit call-site
				// diagnostics, so they never toast and never bump the unseen badge.
				e.unseen = (level != Level::Info && source != "SFML");
				e.stamp = nowSteady;
				e.lastLog = nowSteady;

				s.entries.push_back(e);
				if (s.entries.size() > kMaxEntries)
					s.entries.pop_front();

				++s.revision;
				g_revision.store(s.revision, std::memory_order_release);

				if (level != Level::Info && source != "SFML")
				{
					Alert a;
					a.entryId = e.id;
					a.level = level;
					a.source = source;
					a.message = e.message;
					a.detail = e.detail;
					s.alerts.push_back(std::move(a));
					if (s.alerts.size() > kMaxAlerts)
						s.alerts.erase(s.alerts.begin());
					++s.alertRevision;
					g_alertRevision.store(s.alertRevision, std::memory_order_release);
				}

				logLine = formatLogLine(e);
			}
		}

		if (writeLog && !logLine.empty())
		{
			writeStderrLine(logLine);
			appendLogLine(logLine);
		}
	}

	uint64_t revision()
	{
		return g_revision.load(std::memory_order_acquire);
	}

	uint64_t alertRevision()
	{
		return g_alertRevision.load(std::memory_order_acquire);
	}

	Snapshot snapshot()
	{
		State& s = state();
		std::lock_guard<std::mutex> lock(s.mutex);
		Snapshot snap;
		snap.entries.assign(s.entries.begin(), s.entries.end());
		snap.revision = s.revision;
		return snap;
	}

	std::vector<Alert> takeAlerts()
	{
		State& s = state();
		std::lock_guard<std::mutex> lock(s.mutex);
		std::vector<Alert> out;
		out.swap(s.alerts);
		return out;
	}

	int unseenCount()
	{
		State& s = state();
		std::lock_guard<std::mutex> lock(s.mutex);
		int n = 0;
		for (const auto& e : s.entries)
		{
			if (e.unseen && e.level != Level::Info)
				++n;
		}
		return n;
	}

	void markAllSeen()
	{
		State& s = state();
		std::lock_guard<std::mutex> lock(s.mutex);
		bool changed = false;
		for (auto& e : s.entries)
		{
			if (e.unseen)
			{
				e.unseen = false;
				changed = true;
			}
		}
		if (changed)
		{
			++s.revision;
			g_revision.store(s.revision, std::memory_order_release);
		}
	}

	void clear()
	{
		State& s = state();
		std::lock_guard<std::mutex> lock(s.mutex);
		s.entries.clear();
		s.alerts.clear();
		++s.revision;
		g_revision.store(s.revision, std::memory_order_release);
		++s.alertRevision;
		g_alertRevision.store(s.alertRevision, std::memory_order_release);
	}

	std::string formatEntry(const Entry& e)
	{
		std::string line = "[" + formatClock(e.time, 0, false) + "] " + levelName(e.level) +
			" [" + e.source + "] " + e.message;
		if (e.count > 1)
			line += " (x" + std::to_string(e.count) + ")";
		if (!e.detail.empty())
			line += "\n    " + e.detail;
		return line;
	}

	std::string formatAll()
	{
		const Snapshot snap = snapshot();
		std::string out;
		for (auto it = snap.entries.rbegin(); it != snap.entries.rend(); ++it)
		{
			if (!out.empty())
				out += "\n";
			out += formatEntry(*it);
		}
		return out;
	}

	std::string logPath()
	{
		State& s = state();
		std::lock_guard<std::mutex> lock(s.mutex);
		return s.logPath;
	}

	void replayToConsole()
	{
		if (!consoleAttached())
			return;
		const std::string text = formatAll();
		if (text.empty())
			return;
		std::fputs("--- Gravity Simulator diagnostics ---\n", stderr);
		std::fputs(text.c_str(), stderr);
		std::fputc('\n', stderr);
		std::fflush(stderr);
	}

	void fatalMessageBox(const std::string& title, const std::string& text)
	{
#ifdef _WIN32
		MessageBoxA(nullptr, text.c_str(), title.c_str(), MB_OK | MB_ICONERROR);
#else
		std::fprintf(stderr, "%s: %s\n", title.c_str(), text.c_str());
#endif
	}

	bool loadAppFont(sf::Font& font, const std::string& path)
	{
		if (font.loadFromFile(path))
			return true;
		warn("Font", "Could not load " + path, "Text may be missing or unreadable");
		return false;
	}
}
