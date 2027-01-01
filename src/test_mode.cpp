#include "test_mode.h"
#include "diagnostics.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <crtdbg.h>
#endif

namespace
{
	bool enabled = false;
	bool no_shaders = false;
	bool no_clouds = false;
	int idle_timeout = 600;
	void* owner = nullptr;
	std::string port_file;
	std::filesystem::path settings_folder;

#ifdef _WIN32
	// SFML shows every window it is given, which could also take the focus.
	LRESULT CALLBACK stayHidden(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
	{
		if (message == WM_WINDOWPOSCHANGING)
		{
			auto* change = reinterpret_cast<WINDOWPOS*>(lparam);
			change->flags = (change->flags & ~SWP_SHOWWINDOW) | SWP_NOACTIVATE;
			return 0;
		}
		return DefWindowProcW(window, message, wparam, lparam);
	}
#endif
}

void testmode::enable()
{
	if (enabled)
		return;
	enabled = true;

#ifdef _WIN32
	// No crash, assert or abort dialogs: a script cannot answer them.
	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
	for (const int type : { _CRT_WARN, _CRT_ERROR, _CRT_ASSERT })
	{
		_CrtSetReportMode(type, _CRTDBG_MODE_FILE);
		_CrtSetReportFile(type, _CRTDBG_FILE_STDERR);
	}

	// Settings and saves are all found through APPDATA.
	std::error_code ec;
	settings_folder = std::filesystem::temp_directory_path(ec)
		/ ("gravity-simulator-test-" + std::to_string(GetCurrentProcessId()));
	std::filesystem::remove_all(settings_folder, ec); // left by a game that was killed and had the same number
	std::filesystem::create_directories(settings_folder, ec);
	if (ec)
		diag::error("Test", "Could not create temporary settings folder", ec.message());
	_putenv_s("APPDATA", settings_folder.string().c_str());
#endif
}

bool testmode::isEnabled()
{
	return enabled;
}

sf::WindowHandle testmode::createHiddenWindow(int width, int height)
{
#ifdef _WIN32
	static const wchar_t* class_name = L"GravitySimulatorTest";
	WNDCLASSW window_class{};
	window_class.style = CS_OWNDC;
	window_class.lpfnWndProc = stayHidden;
	window_class.hInstance = GetModuleHandleW(nullptr);
	window_class.lpszClassName = class_name;
	RegisterClassW(&window_class); // fails harmlessly the second time

	// Far off the desktop, so the user's cursor never counts as being over it.
	return CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, class_name, L"Gravity Simulator (test)",
		WS_POPUP, -30000, -30000, width, height, nullptr, nullptr, window_class.hInstance, nullptr);
#else
	return {};
#endif
}

void testmode::pumpMessages()
{
#ifdef _WIN32
	MSG message;
	while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
	{
		TranslateMessage(&message);
		DispatchMessageW(&message);
	}
#endif
}

void testmode::setIdleTimeout(int seconds)
{
	idle_timeout = seconds;
}

void testmode::setOwner(unsigned long processId)
{
#ifdef _WIN32
	owner = OpenProcess(SYNCHRONIZE, FALSE, processId);
	if (!owner)
		diag::error("Test", "Could not watch the owner process", std::to_string(processId));
#endif
}

bool testmode::isAbandoned(double secondsSinceCommand)
{
#ifdef _WIN32
	if (owner && WaitForSingleObject(owner, 0) == WAIT_OBJECT_0)
		return true;
#endif
	return secondsSinceCommand > idle_timeout;
}

void testmode::disableShaders()
{
	no_shaders = true;
}

bool testmode::shadersDisabled()
{
	return enabled && no_shaders;
}

void testmode::showClouds(bool show)
{
	no_clouds = !show;
}

bool testmode::cloudsHidden()
{
	return enabled && no_clouds;
}

void testmode::setPortFile(const std::string& path)
{
	port_file = path;
}

void testmode::writePort(unsigned short port)
{
	if (port_file.empty())
		return;

	// Renamed into place, so a reader never sees a half-written file.
	const std::string partial = port_file + ".tmp";
	{
		std::ofstream out(partial, std::ios::trunc);
		out << port;
	}
	std::error_code ec;
	std::filesystem::rename(partial, port_file, ec);
	if (ec)
		diag::error("Test", "Could not write port file", ec.message());
}

void testmode::cleanup()
{
	if (settings_folder.empty())
		return;
	std::error_code ec;
	std::filesystem::remove_all(settings_folder, ec);
}
