#pragma once

// Windows console visibility helper for the "Show console output" option.
// In Debug builds the process normally inherits the terminal/IDE console: that
// console is never hidden or freed, so toggling the option is a no-op there.
// In Release builds (no console) enabling the option allocates a console on
// demand; only that owned console is shown/hidden.
namespace console
{
	// Idempotent: shows/allocates the console when visible, hides it when not.
	void apply(bool visible);

	// True if AllocConsole() created the console for this process.
	bool owned();
}
