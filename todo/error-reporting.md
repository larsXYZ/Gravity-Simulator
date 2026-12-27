# In-App Error / Warning Reporting & Console Toggle

Status: **Implemented** — in-memory diagnostics only (no log file): toasts, unseen badge, white Diagnostics window, in-memory ring buffer + optional "Show console window" checkbox inside Diagnostics (`1639517`, `b158624`, `13779fe`). Historical design/research notes below; references to `last.log`/rotation are outdated — no log file is written (see `CLAUDE.md`).
User request: *"add some sort of indication when something is wrong program-wise ... if the console is not visible (Release mode) ... maybe an option in the options to show console output?"*

> Note: another agent is concurrently editing `src/main.cpp`, `src/space.cpp/.h`, `src/sim_config.h`, `src/udp_server.cpp` for options persistence + max particles. Line numbers below are approximate as of this investigation; prefer function names. Wait for / merge with that work before touching those files. New files are auto-picked by CMake's `file(GLOB_RECURSE SOURCE "src/*")` **only after re-running CMake configure** (no `CONFIGURE_DEPENDS`).

---

## 1. Current state: what fails silently today

### 1.1 Console & entry point

| Build | Subsystem (`CMakeLists.txt:75-78`) | Entry point (`src/main.cpp`) | What happens to `std::cout` / `std::cerr` / `sf::err()` |
|---|---|---|---|
| Debug | `/SUBSYSTEM:CONSOLE` | `main()` (line ~364) | Visible in terminal. |
| Release / RelWithDebInfo / MinSizeRel | `/SUBSYSTEM:WINDOWS` | `WinMain()` (line ~371) | **No console exists.** stdout/stderr handles are invalid; `fwrite(..., stderr)` in SFML's `DefaultErrStreamBuf` fails silently. Nothing is stored or shown. |

`SFML/Src/SFML/System/Err.cpp`: `sf::err()` is a static ostream writing via `fwrite(..., stderr)` from a `DefaultErrStreamBuf`. It does **not** go through `std::cerr`, so redirecting `std::cerr` alone does not capture SFML errors; `sf::err().rdbuf(...)` is the hook.

TGUI (`TGUI/Include/TGUI/Config.hpp.in:210-234`): `TGUI_PRINT_WARNING` writes to `std::cerr` **only when `!NDEBUG`** (compiled out in Release); `TGUI_ASSERT` also Debug-only. Release gets zero TGUI diagnostics.

### 1.2 Existing diagnostics / silent failure paths

| Location | Condition | Current behavior | User-visible? |
|---|---|---|---|
| `BloomEffect.cpp:5-31` `init` | No shaders / `bright_extract.frag` / `blur.frag` / `bloom_combine.frag` missing or fails | `std::cerr << ...`, returns `false`; `runsim.cpp` falls back to direct drawing via `bloom.isAvailable()` | **No** (feature silently disabled; SFML also logs compile/open errors to `sf::err()`) |
| `BloomEffect.cpp:44-55` `resize` | `sf::RenderTexture::create()` returns `bool` (`SFML/Src/SFML/Graphics/RenderTexture.cpp:52`), return ignored | SFML logs to `sf::err()` only | **No** |
| `object_info.cpp:27-36` `ObjectInfo::ObjectInfo` | `sansation.ttf` load fails | `std::cerr` (+ SFML `sf::err()`) | **No** (text glyphs missing) |
| `visualization.cpp:1167` `VisualizationManager` ctor | legend font load fails | bool stored; `drawLegend` returns silently (`:1210`) | **No** (layer legends vanish) |
| `user_functions.cpp:764, 857` `ProtoSystemFunction`, `AdvancedInOrbitFunction` | `font.loadFromFile("sansation.ttf")` result ignored | Silent | **No** |
| `main.cpp:123, 143` launcher; `runsim.cpp:60` `gui.setFont("sansation.ttf")` | Launcher `sf::Font` fails → ignored. TGUI `tgui::Font` / `gui.setFont` → `tgui::Exception` from `BackendFont::loadFromFile` (`TGUI/src/Backend/Font/BackendFont.cpp:100-108`) | **Uncaught `std::runtime_error` → `std::terminate` crash** (Release: silent; Windows abort dialog if lucky) | Crash / nothing |
| `udp_server.cpp:18-22` `start()` | `recvSocket.bind(port)` fails | `std::cerr`; `runsim.cpp:96-97` resets server | **No** (SFML also logs via `sf::err()`) |
| `udp_server.cpp:72-75` `listenerLoop` | Socket error → `break` | Thread exits silently, server object still exists | **No** |
| `udp_server.cpp:79-82` `sendReply` | `send()` failure | Return ignored | **No** |
| `space.cpp` `Space::loadOptions()` (~320-357) | Missing file (normal first run) / unreadable / corrupt JSON | Silently keeps defaults; `create_directories` error ignored in `optionsPath()` | **No** |
| `space.cpp` `Space::saveOptions()` (~359-383) | `ofstream` fails | `if (!out) return;` | **No** (called from every slider `onValueChange` during drag → must dedup) |
| `space.cpp` `saveStateToFile` / `loadStateFromFile` (~596-604) | Cannot write/read `%APPDATA%/Gravity-Simulator/savestate.json` | Returns `false`; `loadState` fills `err` string | Hotkeys F5/F7 show generic `saveStateInfo` red label "Save failed"/"Load failed" (`space.cpp:1361-1373`), **`err` detail discarded**; duplicates `err` via UDP only (`udp_server.cpp:303-312`) |
| `main.cpp` `getPrevSettings` (73-103) / `saveSettings` (105-119) | Open/read/write fails | Silent return; `start()`/`runDirect()` call `saveSettings` | **No** |
| `runsim.cpp:48-49`, `main.cpp:256, 304` | `sf::RenderWindow::create` / 1x1 temp window creation fails | SFML logs some cases to `sf::err()` (`Window.cpp:90-98, 203`); return void; `window.isOpen()` loop never runs → app exits | **No** (silent immediate exit) |
| `main.cpp:64` | `create_directories` throws | `catch (...) { return "settings.txt"; }` | Falls back silently (acceptable, optionally log warning) |
| `object_info.cpp:130-218` editor numeric fields | `std::stod` throws on invalid input | `catch (...) {}` | **No** (edit silently ignored — low priority) |
| `particles/particle_container.h:299-304` `loadParticles` | HTML/JSON parse `stod` throw | returns false, propagated in `err` | Via UDP `ERR` only / F7 discards detail |
| `main.cpp:229, 280`; `space.cpp` quit button/hotkey Escape | Quit paths | `exit(0)` (skips stack unwinding; UDP listener thread not joined; static dtors still flush) | n/a |

Existing user-visible feedback that already works and should be kept:
- `saveStateInfo` label (bottom-right, red, 12 px): "State saved" / "Save failed" / "Load failed".
- UDP responses: `ERR ...` strings (keep exact formats — scripts/tests depend on them).
- Quit dialog, ticker `eventLabels` (simulation events, not errors).

No global exception handling exists: only `main.cpp:64` `catch(...)`, `benchmark.cpp`/`debug_heat.cpp` (separate console targets), and `stoi/stod` catches noted above. No `SetUnhandledExceptionFilter`, no `std::set_terminate`, no logging anywhere.

---

## 2. Goals / non-goals

**Goals**
1. Every program-level failure (Warning/Error) is recorded with source + message + time, written to a persistent log file, and surfaced in-app when a window exists.
2. Release (no console) users see failures: non-blocking toast for warnings/errors + persistent small badge with count → opens a Diagnostics log window.
3. Existing console output still works in Debug / when console is enabled; optional Options checkbox **"Show console output"** opens/hides a Windows console in Release.
4. No crash / silent death for startup failures: top-level catch + `MessageBoxA` fallback when GUI isn't usable yet.
5. Zero overhead when nothing is logged (no per-frame allocations, no locks in steady state beyond an atomic revision check).

**Non-goals (initially)**
- Full crash dump / minidump (Phase 3 optional).
- Reworking simulation physics/NaN handling.
- Localization (strings are English, like rest of app).
- Replacing UDP `ERR` protocol or the existing `saveStateInfo` label.

---

## 3. Proposed architecture

### 3.1 Core: `src/diagnostics.h` + `src/diagnostics.cpp` (new, no TGUI dependency)

- Singleton `Diagnostics& diagnostics()` (Meyer's singleton) — safe to call from `main`, `Space`, UDP thread, SFML stream tee.
- Entry:
  ```cpp
  enum class DiagLevel { Info, Warning, Error };
  struct DiagEntry {
      uint64_t id;            // monotonic
      DiagLevel level;
      std::string source;     // "Bloom", "Font", "UDP", "Save", "Load", "Options", "Settings", "Window", "Startup", "SFML", "Console"
      std::string message;    // user-facing, concise
      std::string detail;     // optional path / exception text / err
      std::chrono::system_clock::time_point time;
      int count{1};           // dedup counter
      bool unseen{true};      // badge counter
  };
  ```
- Ring buffer cap ~200 entries (`std::deque<DiagEntry>`); newest cached at back. `std::mutex` protects buffer; `std::atomic<uint64_t> revision_` incremented on every mutation so the UI can skip work when unchanged (`if (ui.seenRevision == diagnostics().revision()) return;`).
- API:
  - `diag::info(source, msg, detail = {})`, `diag::warn(...)`, `diag::error(...)`
  - convenience macros/functions or thin helpers: e.g. `diag::errorf` via `std::ostringstream` (built at call site only when needed; no fmt on hot path).
  - `diag::init(logPath = {}, appVersion = "1.4.0")`, `diag::flush()`, `diag::shutdown()` (optional), `diag::revision()`, `diag::snapshot()` (returns copy of entries + revision), `diag::unseenCount()`, `diag::markAllSeen()`, `diag::clear()`, `diag::formatAll()` (for Copy button / log).
- **Dedup/throttle**: when adding, if the newest entry has the same `(level, source, message)` and arrived within e.g. 5 s (or simply is the newest entry), increment `count`, bump its timestamp, keep `id`, mark `unseen=true` again, do **not** emit a new toast. Also check the last N=8 entries by `(level, source, message)` within a cooldown window (e.g. 1500 ms) to collapse slider-drag `saveOptions()` failures and repeated font warnings from 4 sites. Log line still written once per count increment? Prefer: write only the first occurrence + a `" (repeated xN)"`-style line at most once per cooldown to avoid log spam.
- **Sinks** (called after releasing the entry-buffer mutex, or under a separate `logMutex`):
  1. **stderr**: if a console is attached (`GetConsoleWindow() != nullptr` on Windows) or on non-Windows, write `[level] [source] message (detail)` to `std::cerr` (flush). Safe no-op in Release when no console. This preserves Debug visibility.
  2. **Log file**: `%APPDATA%/Gravity-Simulator/last.log` (same dir as `settings.txt`, `options.json`, `savestate.json`; fallback `./last.log` if `APPDATA` unset/creation fails). `init()` renames existing `last.log` → `last.old.log` (overwrite via `rename` with `error_code`) and starts fresh with header `=== Gravity Simulator 1.4.0 (Release) 2026-12-27 12:34:56 ===`. Each line: `[HH:MM:SS.mmm] [WARN] [UDP] message | detail`. Hold open `std::ofstream` (append/trunc) and flush per line, or open/append/close per entry (errors are rare; open-per-line is crash-safe and avoids teardown order issues — either works, open-per-line is simplest). If the log file itself can't be opened, continue silently (stderr only) to avoid recursion.
  3. **SFML capture tee**: install once in `diag::init()`:
     ```cpp
     class SfErrTee : public std::streambuf { ... }; // static storage, lifetime >= sf::err()
     sf::err().rdbuf(&tee);
     ```
     Accumulate until `\n`, trim, classify (`"Failed"`, `"Impossible"`, `"Could not"` → Error; `"Warning"`/`"switching"` → Warning; else Info), add with `source="SFML"`, and also forward to the previous streambuf/stderr for Debug console. Covers `sf::Shader` compile errors, `sf::Font` load errors (`Font.cpp:155-183`), `sf::RenderTexture` failures, `sf::UdpSocket::bind` (`"Failed to bind socket to port N"`), fullscreen fallback notices (`Window.cpp:90-98`). **Do not** generate toasts from `SFML` source by default (avoids duplicate/noisy toasts alongside explicit call-site warnings); they still appear in log/console/Diagnostics window. Must avoid recursion: `diag` writes via raw `fwrite(stderr)`/`std::cerr` with direct streambuf, never `sf::err()`; stop teeing after `shutdown()`/static destruction begins (forward nothing if shutting down). Since SFML's default streambuf is a function-local static in another TU, never dereference the saved previous buffer during exit — either just stop forwarding near exit or write to stderr directly instead of chaining.
- **Early errors**: `diag::init()` + `installSfErrCapture()` at the very top of both `main()` (Debug) and `WinMain()` (Release) in `src/main.cpp` (Release `WinMain` doesn't call `runWithArgs`, so hook both; or call `diag::init()` at top of `runLauncher`/`runDirect` and `WinMain`). Errors raised during `Space` construction / `loadOptions` / `runSim` setup before the loop are stored in the ring buffer; the overlay shows them on the first frame.

### 3.2 In-app UI: `src/diagnostics_ui.h` + `src/diagnostics_ui.cpp` (new, TGUI + SFML)

Keep it out of `diagnostics.cpp` so core stays thread-safe/GUI-free (and `Benchmark`/`HeatDebug` targets, which compile all of `src/*`, stay simple; both already link TGUI/SFML anyway).

Widgets on the existing `tgui::Gui` in `Space::runSim` (`src/runsim.cpp`), added **after** `gui.add(quitDialog)` so they draw on top and are included in `is_mouse_on_widgets` automatically (hidden widgets are skipped there via `isVisible()`):

| Widget | Spec |
|---|---|
| **Toast** (`diagToast`: `tgui::Panel` + `tgui::Label` or transparent `Button`) | Top-center: width `min(560, 80% window)`, x = `(window.x - w)/2`, y = 10. Dark translucent background `sf::Color(20,20,20,235)`, 2px border: Warning = amber `(255,170,40)`, Error = red `(220,60,60)`; white text 13 px, 2 lines max (message + optional detail/source). Text prefix literally `"Warning: "` / `"Error: "` (don't rely on Unicode ⚠ glyph in `sansation.ttf`). Click dismisses and advances the queue; Warning auto-dismisses after ~4 s, Error after ~8 s or stays until clicked (hovering pauses timer). One visible toast; queue newer ones; show `×N` when dedup count > 1. |
| **Badge** (`diagBadge`: `tgui::Button`) | Small 20x20 button with count text (`errors+warnings` unseen; red if any Error unseen, amber if only Warnings). Position e.g. `"100% - 30", "100% - 56"` (above the Options cog at `100% - 30, 100% - 30`) or `"100% - 128", "100% - 32"` — verify vs. `insightButton` (`100% - 103`) and `editObjectButton` (`100% - 62`, only when Object Info active). Hidden when count == 0. `onPress` opens Diagnostics window + `markAllSeen()`. |
| **Diagnostics window** (`diagWindow`: `tgui::ChildWindow::create("Diagnostics")`) | White themed like System Insight / Object Info (`setCloseBehavior(Hide)`, default hidden). ~560x300 centered (`"50% - 280", "50% - 150"`), read-only `tgui::TextArea` (or ListView) listing newest-first `HH:MM:SS  ERROR  [Source]  message (xN)`, wrapped; bottom buttons **Copy** (`sf::Clipboard::setString(formatAll())` — available in `SFML/Include/SFML/Window/Clipboard.hpp:72`), **Clear** (`diag::clear()`), close via title bar. Add a short hint line showing the log file path (`%APPDATA%/Gravity-Simulator/last.log`). |
| **Options menu additions** (`space.cpp` `initSetup`) | Left column currently ends at `maxParticlesSlider` y=222 (h=16) inside 380x360 menu → room at y≈252. Add `tgui::CheckBox::Ptr showConsoleCheckBox = tgui::CheckBox::create("Show console output")` (Phase 2), bound to `config.show_console`; optionally a `"Diagnostics..."` button that opens `diagWindow` (or rely on badge). See §3.4 / §3.5. |

Behavior in `runSim` loop (`src/runsim.cpp`):
- After `gui.add(...)` setup: `DiagnosticsUi diagUi(gui, window); diagUi.init();` (or a `Space` member so callbacks live long enough — TGUI signal lambdas capture `this`; store as `Space` member `DiagnosticsUi` or `std::unique_ptr` set up in `runSim`, destroyed before `gui`/`window`). Note `Space` is constructed in `runDirect` with a temporary 1x1 `tgui::Gui` (to init backend) before `runSim`; do not create diag widgets in `Space` ctor — do it in `runSim` where the real `gui` exists.
- Each frame before draw: `diagUi.update(sf::seconds(dt))` — O(1) atomic revision check; only rebuilds text/visibility when revision changed or a toast timer expires.
- Draw order (`runsim.cpp:280-288`): existing `if (config.show_gui) gui.draw();` draws the widgets. **F1 (hide GUI)**: when `config.show_gui == false` the toast/badge disappear with the HUD. Recommended handling: draw the current toast/badge as a tiny SFML fallback strip (`sf::RectangleShape` + `sf::Text` using a font the overlay owns, loaded in `DiagnosticsUi` from `sansation.ttf`) after the `if (config.show_gui) gui.draw();` block whenever `!config.show_gui && diagUi.hasVisibleAlert()`; world clicks don't matter much then (or check its rect in `runsim.cpp` event loop to dismiss). If font is missing, fallback is the log file + startup MessageBox. Keep full Diagnostics window HUD-only (needs mouse).
- Event handling: widgets handle their own clicks via `gui.handleEvent(event)` (already called at `runsim.cpp:206`); `is_mouse_on_widgets` already prevents world tools under visible toast/badge/window. Clicking an outside area does not close the log window (title-bar close hides it).
- `Space::initSetup` is called before `diagUi` exists; options menu checkbox for console is created there (Phase 2) and calls `applyConsoleShow(checked); saveOptions();`.

### 3.3 Startup / fatal handling (`src/main.cpp`)

- Wrap `main()` and `WinMain()` bodies (both launcher and `runDirect` paths) in:
  ```cpp
  try { ... } catch (const std::exception& e) {
      diag::error("Startup", e.what());
      diag::flush();
      MessageBoxA(nullptr, ..., "Gravity Simulator - Error", MB_OK | MB_ICONERROR);
      return 1;
  } catch (...) { ... return 1; }
  ```
  This catches `tgui::Exception` (derives `std::runtime_error`, `TGUI/Include/TGUI/Exception.hpp:48`) from missing `sansation.ttf` in `tgui::Font`/`gui.setFont`, `std::bad_alloc`, etc. Launcher setup also currently ignores `sf::Font::loadFromFile` result (`main.cpp:123`); route to `diag::warn("Font", ...)`.
- Window creation: check `window.isOpen()` after `create()` in `runSim` (`runsim.cpp:48`); if false → `diag::error("Window", "Could not create window WxH ...")`, `diag::flush()`, show `MessageBoxA` (no render window to toast on) and return early (don't enter loop). Same guard for launcher `settingScreen` (`main.cpp:256`).
- Optional Phase 3: `SetUnhandledExceptionFilter` + `std::set_terminate` writing `%APPDATA%/Gravity-Simulator/crash.log` (raw `WriteFile`/`_write` with preallocated buffer, async-signal-safe-ish) and `MessageBoxW`; keep the filter minimal (SEH handler runs on faulting thread; don't allocate/throw). `MiniDumpWriteDump` optional.

### 3.4 Console toggle (Windows specifics) — `src/console.h` + `src/console.cpp` (or inside `diagnostics.cpp` under `#ifdef _WIN32`)

```cpp
void applyConsoleVisibility(bool visible); // idempotent
bool isConsoleOwned();                     // true if AllocConsole created it
```
- Release starts with no console: `GetConsoleWindow()` returns `nullptr`; `GetStdHandle` invalid; `std::cout`/`std::cerr` silently drop output (buffering may still allocate).
- If `visible`:
  - If `GetConsoleWindow()` is already non-null: if we previously allocated it (`g_ownConsoleHwnd`), `ShowWindow(g_ownConsoleHwnd, SW_SHOW)`; otherwise it's the terminal/Debug console — leave it visible and disable or make the checkbox a no-op (don't hide the parent terminal).
  - Else `AllocConsole()` (ignore failure with `diag::warn("Console", "Could not allocate console")`; fails with `ERROR_ACCESS_DENIED` if a console already exists). On success store `g_ownConsoleHwnd = GetConsoleWindow()`, then:
    ```cpp
    FILE* f = nullptr;
    freopen_s(&f, "CONOUT$", "w", stdout);
    freopen_s(&f, "CONOUT$", "w", stderr);
    freopen_s(&f, "CONIN$",  "r", stdin);
    std::cout.clear(); std::cerr.clear();
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleTitleW(L"Gravity Simulator Console");
    ```
    `sf::err()`'s `fwrite(..., stderr)` and our logger both start working after `freopen_s`; replay recent diagnostics into the fresh console (`diag::replayToConsole()` — nice touch, shows the warning that made the user open the console).
- If `!visible`: if `g_ownConsoleHwnd && IsWindow(...)` → `ShowWindow(g_ownConsoleHwnd, SW_HIDE)` (keep the console attached; avoids `FreeConsole` invalidating stdout/stderr and reopening churn). If not owned, do nothing. Note: closing the allocated console via its X button terminates the process unless a `SetConsoleCtrlHandler` handles `CTRL_CLOSE_EVENT`; acceptable to document, or install a handler that sets a quit flag/`window.close()` (later polish).
- The preference must be applied when entering the game: in `Space::runSim` right after `window.create` (after `Space` ctor already called `loadOptions()`), call `applyConsoleVisibility(config.show_console)`. Also call on checkbox change. (Launcher does not have a console option; its errors go to log + startup MessageBox.)
- `winsock`/`windows.h` include hygiene: define `NOMINMAX`/`WIN32_LEAN_AND_MEAN` before `<windows.h>` (see `main.cpp:369` currently only includes it in Release `WinMain`); keep Windows code in the `.cpp` under `#ifdef _WIN32` with non-Windows stub (`#ifdef __linux__` etc. not required, but keep it compiling if possible).

### 3.5 Persistence & UDP keys (coordinate with concurrent options-persistence work)

Add to `SimConfig` in `src/sim_config.h`:
```cpp
bool show_console{ false };            // options.json key "show_console"
bool error_notifications{ true };      // optional: toasts on/off (badge/log still on); key "error_notifications"
```
- `Space::loadOptions()` / `Space::saveOptions()` (`src/space.cpp`): read/write `"show_console"` (0/1, default 0) and optional `"error_notifications"` alongside existing keys (same `readBool` helper / json line style). Do **not** put `show_console` in `dumpState()` (per-session save state) unless desired; not needed for savestate.
- `syncConfigToWidgets()`: `showConsoleCheckBox->setChecked(config.show_console)` (guard with `suppress_option_save` if needed; checkbox `onChange` sets config + `applyConsoleVisibility` + `saveOptions()`). `refreshOptionLabels()` not needed.
- Optional UDP: `SET show_console 0|1`, `GET show_console` in `udp_server.cpp` (apply visibility immediately when set via UDP — `handleCommand` has `space`; easiest: `SET` sets `config.show_console` and `Space::syncConfigToWidgets` / `processCommands` caller applies console visibility; note `runsim.cpp:215-216` calls `syncConfigToWidgets()` when a command was processed, so calling `applyConsoleVisibility(config.show_console)` inside `syncConfigToWidgets()` covers UI + UDP + key sources). Add `CLAUDE.md` row when implemented. Keep `ERR`/`OK` format consistent.
- Default for `error_notifications` = true (toasts shown). If disabled: warnings/errors still logged and badge still appears.

---

## 4. Integration map: call site → diagnostic

| File / function (approx.) | New call | Level | Toast? | Notes |
|---|---|---|---|---|
| `BloomEffect.cpp` `BloomEffect::init` | `diag::warn("Bloom", "Bloom disabled: shaders not available")` / `"...failed to load <name>"` | Warning | yes | Replace `std::cerr`/`std::cout`; feature degrades gracefully, game still runs. Keep logging success as `diag::info("Bloom", "Initialized WxH")` or drop. SFML `sf::err` tee adds low-level detail to log. |
| `BloomEffect.cpp` `resize` | check `create()` bool → `diag::warn("Bloom", "Failed to create bloom render texture")` (dedup) | Warning | once | Optional check; SFML already logs. |
| `object_info.cpp` ctor | `diag::warn("Font", "Could not load sansation.ttf (Object Info text may be missing)")` | Warning | yes (dedup with other font sites: use same message `"Could not load sansation.ttf"` so 4 sites collapse to ×N) | Replace cerr/cout. Better: shared helper `bool loadAppFont(sf::Font&, const char* purpose)` in diagnostics/util that loads and warns once. |
| `visualization.cpp:1167` | same font message via helper | Warning | dedup | |
| `user_functions.cpp:764, 857` | same helper | Warning | dedup | |
| `main.cpp:123` launcher `sf::Font` | same helper | Warning | no UI yet → log + console; queued until... launcher has no toast → visible in log; could show `MessageBoxA` only if fatal (TGUI font throw) | |
| `main.cpp` `runLauncher`/`runDirect`/`WinMain`/`main` | top-level try/catch → `diag::error("Startup", e.what())` + `diag::flush()` + `MessageBoxA` | Error | n/a (MessageBox) | Catches TGUI font exception, `bad_alloc`, etc. |
| `runsim.cpp` `runSim` window create | if `!window.isOpen()` → `diag::error("Window", "Failed to create window ...")` + MessageBoxA + return | Error | n/a | Also launcher `settingScreen`. |
| `udp_server.cpp:18-22` bind fail | `diag::error("UDP", "Failed to bind UDP port N (already in use?)")` | Error | yes | Keep returning false; `runsim` still resets server. |
| `udp_server.cpp:72-75` listener loop error | `diag::warn("UDP", "UDP listener stopped (socket error)")` | Warning | yes (once) | Runs on listener thread → mutex required. |
| `udp_server.cpp` `DUMP`/`LOAD` failures | log as `diag::info`/`warn("UDP", ...)` (no toast; caller gets `ERR`); keep `ERR` text identical | Info/Warn | no | Scripting errors shouldn't pop toasts. |
| `space.cpp` F5 save (`saveStateToFile`) | on fail: `diag::error("Save", "Could not save state to <path>")`; on success `diag::info("Save", "State saved to <path>")` | Error/Info | fail only | Keep `saveStateInfo` text as-is. |
| `space.cpp` F7 load (`loadStateFromFile`) | on fail: `diag::error("Load", "Could not load state", err)` (include `err`); also set `saveStateInfo` text to `"Load failed"` (unchanged) | Error | yes | Show `err` detail in toast/log (“cannot read path”, “no bodies array”, etc.). |
| `udp_server.cpp` `LOAD` fail | already returns `ERR <err>`; add `diag::info("Load", ...)` (no toast) | Info | no | |
| `space.cpp` `loadOptions` | if file exists but unreadable/invalid/empty-when-nonempty → `diag::warn("Options", "options.json could not be read; using defaults")` + detail path | Warning | yes | Missing file = normal first run → no warning. Validate JSON minimally (at least one recognized key or `{` prefix); keep tolerant fallback. |
| `space.cpp` `saveOptions` | `if (!out) { diag::error("Options", "Could not save options to <path>"); return; }` | Error | yes, deduped | Called on every slider tick → dedup/cooldown essential. Only re-log after a successful save resets. |
| `space.cpp` `optionsPath`/`saveStatePath` | `create_directories` with `error_code`; on error warn once (`"Could not create configuration directory"`, detail `ec.message()` + path) | Warning | yes | Called repeatedly; dedup key handles it. |
| `main.cpp` `saveSettings` | on open fail `diag::error("Settings", "Could not save settings to <path>")` | Error | queued → shown at first frame in game (`runDirect` calls it before `runSim`) | Launcher `start()` path: queued too; GUI of game will show it. |
| `main.cpp` `getPrevSettings` | open fail only if file existed (distinguish `!exists` normal); malformed numbers → warn | Warning | launcher has no toast → log file | |
| `object_info.cpp` numeric edit catches | optional `diag::warn("Editor", "Invalid number ignored", fieldName)` | Warning | optional (dedup) | Low priority; fields only commit on Enter. |
| `main.cpp:229,280` / `space.cpp` `exit(0)` | call `diag::flush()` before exit; Phase 3 replace with graceful `window.close()` / quit flag so `runSim` returns and `UdpCommandServer` joins its thread | Info | no | Avoid joining issues on quit. |

Toast policy: **Warning & Error → toast** (unless `source` is `"SFML"` or `"UDP"` script errors); **Info → log/console/Diagnostics window only** (plus existing UI like `saveStateInfo`). Badge counts unseen warnings+errors.

---

## 5. Phased implementation plan

### Phase 1 — Core reporting + in-game toasts/badge/log window (main request)
1. Add `src/diagnostics.h/.cpp`: singleton, levels, ring buffer (cap 200), dedup/cooldown, atomic revision, stderr sink, `last.log` (rotate to `last.old.log`), `sf::err()` tee, `formatAll`, unseen tracking.
2. Add `src/diagnostics_ui.h/.cpp`: toast panel, badge button, Diagnostics `ChildWindow` (TextArea + Copy/Clear + log path hint), `update()` with revision check + timers, optional SFML fallback strip for F1-hidden HUD.
3. Hook in `src/main.cpp`: `diag::init()` at top of `main`/`WinMain`, install SFML tee; wrap startup in try/catch + `MessageBoxA` + non-zero return; launcher font warning; settings save/load errors; window-open failure guard.
4. Hook in `src/runsim.cpp` `Space::runSim`: create `DiagnosticsUi` after `gui.add(quitDialog)`; call `update()` in loop; draw (TGUI via existing `gui.draw()`; F1 fallback after); check `window.isOpen()` and UDP bind failure reporting (already via `udp_server`).
5. Replace/extend call sites in `src/BloomEffect.cpp`, `src/object_info.cpp`, `src/visualization.cpp`, `src/user_functions.cpp`, `src/space.cpp` (F5/F7, options load/save, path dirs), `src/udp_server.cpp` (bind/listener; keep UDP `ERR` strings unchanged). Add shared `loadAppFont` helper (in diagnostics.h/.cpp or small util) to dedup font warnings.
6. Re-run CMake configure (new files under `src/`) and build Debug + Release; verify (see §7).

### Phase 2 — Show-console option + persistence + diagnostics polish
1. Add `src/console.h/.cpp` (Windows `AllocConsole`/`ShowWindow`/`freopen_s`, own-console tracking, `replayToConsole`).
2. Add `SimConfig::show_console` (+ optional `error_notifications`), `loadOptions`/`saveOptions` keys, `syncConfigToWidgets` (applies visibility + sets checkbox), Options checkbox `"Show console output"` at left column y≈252 in `space.cpp` `initSetup` (`kMenuH` stays 360; verify no overlap with close button/bottom), optional `"Diagnostics..."` button. Make sure `suppress_option_save` guards apply as for existing widgets. Coordinate with the concurrent options-persistence agent's key ordering/format (append `"show_console"` last to minimize merge conflicts).
3. Apply on startup in `runSim` after window create; call from `syncConfigToWidgets` so UDP `SET show_console` (if added) works. Update `CLAUDE.md` SET/GET table only after implementation.
4. Polish: `error_notifications` toggle (suppress toasts only), Copy button, “Clear”, maybe open Diagnostics window from Options; ensure toast hover pauses dismiss.

### Phase 3 — Hardening (optional)
1. `SetUnhandledExceptionFilter` + `std::set_terminate` → append `crash.log` (`last.log` already has path) + `MessageBoxW` (minimal, no allocations in filter); optional minidump via `MiniDumpWriteDump`.
2. Replace `exit(0)` quit paths with graceful shutdown (quit flag/`window.close()`; `runSim` returns; `Space`/`UdpCommandServer` destructors join listener thread; logger flushes), both in `space.cpp` quit button/hotkey and `main.cpp`.
3. `SetConsoleCtrlHandler` for allocated console close; `FreeConsole` path if hiding via detach is preferred (not recommended).
4. Debug-only `std::cerr` tee for TGUI `TGUI_PRINT_WARNING`; object-editor invalid-number warnings; check remaining `sf::RenderTexture::create` return values.

---

## 6. Risks & pitfalls

| Area | Risk | Mitigation |
|---|---|---|
| Threading | UDP listener thread logs (`listenerLoop` error); future threads. | Mutex in `Diagnostics`; never call UI/`sf::err` from logger; release buffer lock before file write or use separate log mutex; UI only touches snapshot on main thread. |
| Re-entrancy | `sf::err()` tee → diag → stderr/log; if diag wrote back to `sf::err()` infinite recursion. | Logger writes via `std::cerr`/`fwrite(stderr)` only, never `sf::err()`; tee forwards nothing back into `sf::err()`; guard `teeActive` flag; stop forwarding at shutdown (SFML static destruction order). |
| Spam / performance | `saveOptions()` fires per slider tick; repeated font warnings from 4 sites; `sf::err` per failed call during resize; per-frame work. | Dedup `(level, source, message)` + cooldown, `×N` counts, toast queue limits (1 visible); `revision` atomic fast-path in UI; `sf::err` tee does not toast by default. |
| Release vs Debug | Release has no console (`/SUBSYSTEM:WINDOWS`, `WinMain`); TGUI warnings compiled out (`!NDEBUG`); `TGUI_ASSERT` Debug-only; `sf::err` writes to stderr via `fwrite`, not `std::cerr`. | Log file + toasts are primary; console optional; don't depend on TGUI warnings for user-facing errors. |
| Console toggling | `AllocConsole` fails if console exists; closing allocated console kills app; `FreeConsole` invalidates stdout/stderr; `freopen_s` needed to bind C++ streams; buffering; Debug/terminal console must not be hidden; `AllocConsole` creates a new window from a GUI-subsystem process (works, but `GetStdHandle` initially invalid). | Track `g_ownConsoleHwnd`; hide/show via `ShowWindow` instead of `FreeConsole`; check `GetConsoleWindow()` first; `freopen_s` + `clear()`; document close-console behavior; handler in Phase 3. |
| CMake glob | New `.cpp` files in `src/` won't be compiled until CMake re-configures (`file(GLOB_RECURSE SOURCE "src/*")` without `CONFIGURE_DEPENDS`); `Benchmark`/`HeatDebug` also compile all `src/*`. | Re-run `cmake -S . -B build` (and other build dirs) after adding files; keep `diagnostics.cpp` free of GUI deps so extra targets link fine (they already link sfml/tgui). |
| Concurrent edits | Other agent currently editing `main.cpp`, `space.cpp/.h`, `sim_config.h`, `udp_server.cpp` (options persistence/max particles). | Don't edit those files until that work lands, or merge carefully; append new options keys (`show_console`, `error_notifications`) at end of JSON/struct; check `suppress_option_save` and `syncConfigToWidgets` conventions. |
| UI hit-testing / overlap | `is_mouse_on_widgets` scans all visible top-level `gui` widgets — visible toast/badge/log window block world clicks under them (desired). Toast top-center may overlap centered Options/Quit dialogs; F1 hides HUD widgets. | Keep toast narrow at top-center, hidden when empty; add widgets after dialogs so they draw on top; verify F1 fallback; screenshot check. |
| Font failure | If `sansation.ttf` is missing, TGUI throws before any in-game UI exists; SFML `sf::Text` toasts can't render text either. | Startup try/catch + `MessageBoxA` (fatal); log file records details; TGUI font load failure is the one fatal resource error. |
| Headless / screenshot tests | Tests use `.claude/screenshot.py` and window title "Gravity Simulator"; extra windows/console could disturb `getWindowsWithTitle` (console titled differently: "Gravity Simulator Console" vs exact match "Gravity Simulator" — pygetwindow title match might match substring! Use a distinct title like `"Gravity Simulator - Console"` and verify `getWindowsWithTitle` doesn't pick console window; or keep console hidden by default). | Console off by default (`show_console=false`); check `screenshot.py` behavior; toasts only appear on actual warnings/errors so clean runs are unchanged. |
| `exit(0)` / teardown | `exit(0)` in quit paths skips destructors; UDP listener thread may still run while statics are destroyed. | Phase 3 graceful quit; at minimum `diag::flush()` before `exit(0)`. |
| Windows-only assumptions | `MessageBoxA`, `AllocConsole`, `SetUnhandledExceptionFilter`, `windows.h` (`NOMINMAX`). | Keep Windows code in `.cpp` under `#ifdef _WIN32`; avoid leaking `windows.h` into headers included by TGUI (macro collisions with `min/max`/`Rectangle` etc.); use `MB_ICONERROR`, `CP_UTF8`. |
| Persistence interactions | `Space::loadOptions()` runs in `Space` ctor before `runSim`; `runDirect` constructs `Space` with a temporary 1x1 TGUI gui then closes it before `runSim`. | Only create diag widgets in `runSim`; apply console visibility in `runSim` (config already loaded); store startup warnings in ring buffer for first-frame display. |

---

## 7. Test & verification plan

Launch (own build dir/port to avoid locking the main Debug instance):
`Gravity-Simulator.exe --skip-launcher --windowed --udp-server 5555 --width 800 --height 600`; screenshot with `python .claude/screenshot.py`; UDP `KEY F5` / `KEY F7`, etc. Kill with `taskkill //F //IM Gravity-Simulator.exe`.

| # | Scenario | How to trigger | Expected |
|---|---|---|---|
| 1 | Clean run | Launch normally | No toast/badge; `%APPDATA%/Gravity-Simulator/last.log` has header (+ optional Info lines), no errors; UI unchanged. |
| 2 | Shader failure | In exe dir rename `resources/shaders/blur.frag` → `blur.frag.bak`; launch | Warning toast at top-center ("Bloom disabled: failed to load blur.frag"), badge "1", log line `[WARN] [Bloom] ...` + `[SFML] Failed to open shader file ...`, console output in Debug; bloom off, game runs. Restore file. |
| 3 | Font failure (fatal) | Rename `sansation.ttf` in exe dir; launch | `MessageBoxA` error (mentions failed to load sansation.ttf), `last.log` has `[ERROR] [Startup] ...`, process exits non-zero; no silent crash. Test both launcher and `--skip-launcher`. Restore. |
| 4 | UDP bind conflict | Launch second instance with same `--udp-server 5555` | Second instance shows Error toast "Failed to bind UDP port 5555...", badge, log line; first instance still responds PING; second instance otherwise runs. |
| 5 | Load failure (F7) | Corrupt/remove `%APPDATA%/Gravity-Simulator/savestate.json` (or write `{bad`), send UDP `KEY F7` | `saveStateInfo` still shows "Load failed"; Error toast includes detail ("cannot read ..."/"no bodies array"); log line; screenshot. Also `LOAD missing.json` over UDP returns `ERR cannot read ...` unchanged (no toast). |
| 6 | Save failure (F5) | Make `%APPDATA%/Gravity-Simulator/savestate.json` unwritable (e.g. create a directory with that name, or read-only) and send `KEY F5` | `saveStateInfo` "Save failed"; Error toast "Could not save state to ..."; log line. Restore. |
| 7 | Options persistence failure | Make `options.json` unreadable dir/read-only; toggle options/slider repeatedly | One Error toast + one log entry (dedup, not per slider tick); when fixed, next save succeeds and no further warnings. Corrupt `options.json` with junk → launch shows Warning "options.json could not be read; using defaults". |
| 8 | Console toggle | Release build: open Options, check "Show console output" | Console window opens showing title + replayed/new log lines; uncheck hides it; restart with `"show_console": 1` persists and opens console at startup. Debug build: toggle doesn't spawn duplicate/hide terminal (checkbox no-op when external console exists). Verify `options.json` contains `"show_console"`. |
| 9 | Diagnostics window | Click badge (or Options → Diagnostics) after triggering several warnings/errors | White ChildWindow lists newest-first entries with time/level/source/message/×N; Copy puts text on clipboard (`sf::Clipboard`); Clear empties list; badge unseen count resets on open; title-bar close hides. |
| 10 | F1 hidden HUD | Trigger warning/error then `KEY F1` | With HUD hidden, fallback alert strip still visible (or documented limitation + log file); `KEY F1` restores HUD with badge. |
| 11 | Thread safety / login thread | Bind fail + listener error; rapid slider drag with failing `storage`; run 10 s | No crash/deadlock; log file lines complete; `PING` responsive. |
| 12 | Exit / UDP server cleanup | Quit via Options→Quit, quit dialog, window X | Process exits cleanly; no hang/crash; log file flushed; UDP port released (second instance can bind). |
| 13 | Other targets compile | `cmake --build build --config Debug --target Benchmark HeatDebug` | New files compile in all targets (no GUI deps in core). |
| 14 | Release runtime | Build Release, run `--skip-launcher --windowed --udp-server 5557` | No console by default; toasts/badge/log work; console checkbox opens a real console; `last.log` written under `%APPDATA%`. |
| 15 | Existing tests unaffected | UDP `PING/ADD/STATE/DUMP/LOAD/SET/GET/KEY` responses | Exact same `OK`/`ERR` strings; `STEP`/`SEED`/`RESET` unaffected; screenshots of clean run identical apart from no extra widgets. |

---

## 8. Open decisions (recommended defaults)

1. Toast placement/lifetime: top-center, warnings 4 s, errors 8 s + click-to-dismiss; persistent badge until Diagnostics opened. (Recommended; easy to tweak constants in `diagnostics_ui.cpp`.)
2. Should `Info` entries toast? No — log/console/window only; existing `saveStateInfo` covers "State saved/loaded".
3. Console hide strategy: `ShowWindow(SW_HIDE/SW_SHOW)` on owned console vs `FreeConsole` — recommend Show/Hide (no stream invalidation). Only show/hide if we allocated it (`AllocConsole`).
4. `sf::err()` lines: log/console/Diagnostics window only (no toast) to avoid duplicate/noisy toasts; explicit `diag::warn/error` at our call sites drives toasts. (Could optionally promote uncaptured SFML "Failed"/"Impossible" lines to a single deduped error toast if desired.)
5. F1 hidden HUD: minimal SFML alert strip fallback vs HUD-only. Recommend minimal strip if cheap; otherwise document.
6. Log file: truncate+rotate `last.log` → `last.old.log` per launch (recommended) vs append forever with size cap. Location `%APPDATA%/Gravity-Simulator/last.log` (matches settings/options/savestate).
7. Phase 3 crash handler: `SetUnhandledExceptionFilter` + `set_terminate` writing `crash.log` + MessageBox; minidump optional.
