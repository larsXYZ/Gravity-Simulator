#include "console.h"

#include "diagnostics.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdio>
#include <iostream>
#endif

namespace
{
#ifdef _WIN32
	HWND g_ownedConsoleHwnd = nullptr;
	bool g_consoleAllocated = false;
#endif
}

namespace console
{
	void apply(bool visible)
	{
#ifdef _WIN32
		if (visible)
		{
			const HWND current = GetConsoleWindow();
			if (current != nullptr)
			{
				// Already attached to a console. Only reveal/hide the one we
				// allocated ourselves; never touch an inherited terminal/IDE console.
				if (g_consoleAllocated && g_ownedConsoleHwnd != nullptr && IsWindow(g_ownedConsoleHwnd))
					ShowWindow(g_ownedConsoleHwnd, SW_SHOW);
				return;
			}

			if (!AllocConsole())
			{
				diag::warn("Console", "Could not allocate console window");
				return;
			}

			g_consoleAllocated = true;
			g_ownedConsoleHwnd = GetConsoleWindow();

			FILE* f = nullptr;
			freopen_s(&f, "CONOUT$", "w", stdout);
			freopen_s(&f, "CONOUT$", "w", stderr);
			freopen_s(&f, "CONIN$", "r", stdin);
			std::cout.clear();
			std::cerr.clear();
			SetConsoleOutputCP(CP_UTF8);
			SetConsoleTitleW(L"Gravity Simulator Console");

			diag::replayToConsole();
		}
		else
		{
			if (g_consoleAllocated && g_ownedConsoleHwnd != nullptr && IsWindow(g_ownedConsoleHwnd))
				ShowWindow(g_ownedConsoleHwnd, SW_HIDE);
			// Inherited consoles are deliberately left untouched.
		}
#else
		(void)visible;
#endif
	}

	bool owned()
	{
#ifdef _WIN32
		return g_consoleAllocated;
#else
		return false;
#endif
	}
}
