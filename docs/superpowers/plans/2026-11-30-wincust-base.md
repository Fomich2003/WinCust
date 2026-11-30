# WinCust Base (stage 1, Windows 11) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A Windows 11 app that previews, applies and fully reverts safe personalization settings, shows two light widgets, and explains the PC and its BIOS without changing anything on first launch.

**Architecture:** `WinCustEngine.exe` (C++20, tray, per user) owns every write, the journal, the 15 s timer and the widgets. `WinCust.exe` (C++ WebView2 shell with a React page) only sends messages over a named pipe. Engine logic lives in a static library `wincust_core` so tests never touch real settings.

**Tech Stack:** C++20, MSVC, Windows SDK 26100, CMake, WIL-free Win32, Direct2D, WebView2, nlohmann/json, doctest; React 19 + TypeScript + Vite.

**Spec:** `docs/superpowers/specs/2026-11-30-wincust-base-design.md`

## Global Constraints

- Windows 11 x64; both exes `asInvoker`; stage 1 writes only under HKCU plus the wallpaper API.
- No code injection, drivers, services, opening of other processes, network requests or telemetry.
- Never touch Defender, UAC, Windows Update, Secure Boot, TPM, VBS, HVCI.
- The UI sends setting ids only; the engine rejects unknown ids, wrong types, out-of-range values.
- First launch changes nothing. Autostart is off until enabled.
- Auto-rollback: 15 seconds, timed in the engine.
- Budget: engine with both widgets <= 20 MB private memory, <= 0.2% CPU over 10 idle minutes.
- No code copied from Windhawk, TranslucentTB (GPL-3.0) or Rainmeter (GPL-2.0).
- Tests use `HKCU\Software\WinCust\Test` and temp folders only.
- UI texts: Ukrainian and English, one file per language.

## Review Focus

1. A value absent in the registry (e.g. `TaskbarAl`): restore must delete it, not write 0. (Task 2)
2. Engine killed between two writes of one Apply: next start restores every value. (Task 3)
3. A setting changed outside WinCust after Apply: restore lists it and does not overwrite silently. (Task 3)
4. Corrupt or truncated `config.json` or journal: no crash, file kept as `.bad`, no blind writes. (Task 3)
5. Monitor unplugged with a widget on it: the widget returns to a visible screen. (Task 6)

---

### Task 1: Project skeleton and allowlist

**Files:** Create `CMakeLists.txt`, `engine/core/settings.h`, `engine/core/settings.cpp`, `engine/tests/settings_test.cpp`, `.gitignore`

**Interfaces:**
- Produces: `struct SettingDef { std::string id; std::wstring subkey; std::wstring name; DWORD min; DWORD max; };`, `const std::vector<SettingDef>& settingDefs();`, `const SettingDef* findSetting(std::string_view id);`, `bool isValid(const SettingDef&, DWORD value);`

- [ ] **Step 1:** Write tests: `findSetting("taskbar.alignment")` is non-null with range 0..1; `findSetting("HKLM\\anything")` is null; `isValid(alignment, 2)` is false; every def's subkey starts with `Software\Microsoft\Windows\CurrentVersion\`; ids are unique.
- [ ] **Step 2:** Run `ctest --preset debug`. Expected: build fails, settings not defined.
- [ ] **Step 3:** Implement with exactly these ids (all DWORD): `theme.apps` (Themes\Personalize, AppsUseLightTheme, 0..1), `theme.system` (SystemUsesLightTheme, 0..1), `theme.transparency` (EnableTransparency, 0..1), `theme.accentOnTaskbar` (ColorPrevalence, 0..1), `taskbar.alignment` (Explorer\Advanced, TaskbarAl, 0..1), `taskbar.seconds` (ShowSecondsInSystemClock, 0..1), `taskbar.taskView` (ShowTaskViewButton, 0..1), `taskbar.search` (Search, SearchboxTaskbarMode, 0..3). Wallpaper is handled in Task 4.
- [ ] **Step 4:** Run `ctest --preset debug`. Expected: all pass.
- [ ] **Step 5:** Commit `Add project skeleton and settings allowlist`.

### Task 2: Registry access and snapshot

**Files:** Create `engine/core/registry.h/.cpp`, `engine/core/snapshot.h/.cpp`, `engine/core/atomic_file.h/.cpp`, `engine/tests/snapshot_test.cpp`

**Interfaces:**
- Produces: `struct RegValue { bool present; DWORD type; std::vector<BYTE> data; bool operator==(const RegValue&) const; };`, `class RegistryRoot { public: explicit RegistryRoot(std::wstring prefix = L""); std::optional<RegValue> read(const SettingDef&) const; bool writeDword(const SettingDef&, DWORD) const; bool restore(const SettingDef&, const RegValue&) const; };` (`read` returns nullopt only on access error; absent is `present=false`), `using Snapshot = std::map<std::string, RegValue>;`, `nlohmann::json toJson(const Snapshot&)`, `std::optional<Snapshot> snapshotFromJson(const nlohmann::json&)`, `bool writeFileAtomic(const std::filesystem::path&, std::string_view)` (temp file, flush, `ReplaceFile`/`MoveFileEx`).

- [ ] **Step 1:** Tests under prefix `Software\WinCust\Test\`: absent value round-trips as absent and `restore` deletes it; DWORD 1 -> write 0 -> restore gives 1; a REG_SZ value found where a DWORD is expected is restored byte-for-byte; snapshot JSON round-trip is equal; malformed JSON gives nullopt; `writeFileAtomic` leaves the old content when the target is locked.
- [ ] **Step 2:** Run ctest. Expected: FAIL.
- [ ] **Step 3:** Implement. **Step 4:** Run ctest. Expected: pass. **Step 5:** Commit `Add registry access and snapshots`.

### Task 3: Apply, journal and rollback

**Files:** Create `engine/core/apply.h/.cpp`, `engine/core/config.h/.cpp`, `engine/tests/apply_test.cpp`, `engine/tests/crash_child.cpp`

**Interfaces:**
- Consumes: Task 1, Task 2.
- Produces: `class ApplyService { public: ApplyService(RegistryRoot, std::filesystem::path dir, std::function<void()> notify); struct Result { bool ok; std::string failedId; }; Result apply(const std::map<std::string, DWORD>&); bool hasPending() const; bool keep(); bool undo(); bool recover(); struct RestoreReport { bool done; std::vector<std::string> changedOutside; std::vector<std::string> failed; }; RestoreReport restoreOriginal(bool overwriteOutside); };`, `struct Config` with `load(path)` / `save(path)`.

- [ ] **Step 1:** Tests: apply one unknown id writes nothing; apply of two values where the second write fails leaves both at old values and names the failed id; `undo` after `apply` equals before; `keep` then `undo` changes nothing; original snapshot is not overwritten by a second apply; `recover` with a pending journal restores; corrupt journal is renamed `.bad` and writes nothing; corrupt config loads defaults and keeps `.bad`; value changed outside after apply appears in `changedOutside` and stays until `overwriteOutside=true`.
- [ ] **Step 2:** Crash test: child process exits by `TerminateProcess` at points `afterOriginal`, `afterJournal`, `afterFirstWrite`, `afterAllWrites`, `beforeKeep` (env `WINCUST_CRASH_AT`, compiled only into the test child); parent calls `recover()` and asserts all values equal the start.
- [ ] **Step 3:** Run ctest, expect FAIL. Implement: original snapshot -> journal (pending, with old and new values) -> writes -> read back -> notify. Run ctest, expect pass. Commit `Add apply with journal and rollback`.

### Task 4: Engine process: pipe, timer, notify, wallpaper, restore switch

**Files:** Create `engine/app/main.cpp`, `engine/app/pipe_server.h/.cpp`, `engine/app/tray.h/.cpp`, `engine/core/protocol.h/.cpp`, `engine/core/wallpaper.h/.cpp`, `engine/app/engine.manifest`, `shared/protocol.md`, `engine/tests/protocol_test.cpp`

**Interfaces:**
- Produces: JSON lines, max 64 KB. Requests `{"id":n,"cmd":"getState|apply|keep|undo|restoreAll|pcInfo|advice|setWidgets|getConfig|setConfig|installedApps|uninstallApp|accounts|restartToFirmware"}`; replies `{"id":n,"ok":bool,...}`; event `{"event":"pending","secondsLeft":n}`. `std::string handleMessage(std::string_view line, ServiceContext&)`.

- `uninstallApp` takes a known app id only; the engine looks the command up in the registry itself and opens it only after `confirm:true`. `setConfig` covers autostart (HKCU Run) and widgets.

- [ ] **Step 1:** Tests for `handleMessage`: unknown cmd, missing id, 70 KB line, non-object JSON, and `apply` with a registry path all return `ok:false` and change nothing; valid apply goes pending and returns `secondsLeft:15`.
- [ ] **Step 2:** Run, expect FAIL; implement; pass. Pipe `\\.\pipe\WinCust-<session id>-<user SID>`, DACL owner only, `PIPE_REJECT_REMOTE_CLIENTS`; single instance by mutex; `WM_SETTINGCHANGE` with `ImmersiveColorSet` and `TraySettings`; `--restore` runs `restoreOriginal(false)` and exits with code 0 only when done.
- [ ] **Step 3:** Integration test: a client sends `apply` against the test root, disconnects, and after 15 s the value is back. Commit `Add engine process with pipe and rollback timer`.

### Task 5: PC info, advisor, installed apps, accounts

**Files:** Create `engine/core/pcinfo.h/.cpp`, `engine/core/advisor.h/.cpp`, `engine/core/installed_apps.h/.cpp`, `engine/core/accounts.h/.cpp`, `rules/bios.json`, `engine/tests/advisor_test.cpp`, `engine/tests/installed_apps_test.cpp`

**Interfaces:**
- Produces: `struct PcInfo` (every field `std::optional`), `PcInfo readPcInfo()`, `std::vector<Advice> advise(const PcInfo&, const nlohmann::json& rules)` where `Advice { std::string id; enum class Status { Good, Improve, Unknown } status; }`, `std::vector<InstalledApp> findApps(const std::vector<HKEY-rooted paths>&)`, `std::vector<Account> listAccounts()`.

- [ ] **Step 1:** Tests: Secure Boot missing gives Unknown, never Improve; 2 modules at 3200 gives Good for dual channel; a rule without `source` is rejected at load; fake uninstall entries find Windhawk, Rainmeter, Wallpaper Engine, and ignore an unknown app and an entry without UninstallString; an uninstall string is never returned to the UI, only the app id.
- [ ] **Step 2:** FAIL -> implement -> pass. Commit `Add PC info, BIOS advisor and installed app detection`.

### Task 6: Widgets

**Files:** Create `engine/app/widgets/widget_window.h/.cpp`, `clock_widget.cpp`, `system_widget.cpp`, `activity_monitor.h/.cpp`, `engine/core/placement.h/.cpp`, `engine/tests/placement_test.cpp`

**Interfaces:**
- Produces: `RECT clampToMonitors(RECT wanted, const std::vector<RECT>& monitors)`, `bool shouldPause(ActivityState)`.

- [ ] **Step 1:** Tests: rect on a missing monitor moves fully inside the nearest one; rect larger than the monitor keeps its top-left visible; `shouldPause` is true for full screen, locked, display off, false otherwise.
- [ ] **Step 2:** FAIL -> implement -> pass. Layered, `WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT` outside edit mode, Direct2D, timers aligned to the minute / 2 s.
- [ ] **Step 3:** Commit `Add clock and system widgets`.

### Task 7: WebView2 shell and React window

**Files:** Create `shell/main.cpp`, `shell/shell.manifest`, `ui/` (Vite app), `ui/src/i18n/uk.json`, `ui/src/i18n/en.json`, `ui/src/engine.ts`, `ui/src/pages/{Wizard,Looks,Taskbar,Widgets,Pc,Safety}.tsx`, `ui/src/Preview.tsx`, tests beside them (Vitest)

**Interfaces:** Consumes the Task 4 protocol through `send(cmd, payload): Promise<Reply>`.

- [ ] **Step 1:** Vitest: changing a control updates the preview and sends nothing; Apply sends only changed ids; the countdown shows and Keep/Undo send their command; wizard order is apps, language, user, main; every app defaults to Keep; every uk key exists in en.
- [ ] **Step 2:** FAIL -> implement -> pass. Shell blocks navigation off the virtual host, new windows, downloads, dev tools in release; CSP `default-src 'self'`; starts the engine if it is not running; exits fully on close.
- [ ] **Step 3:** Commit `Add window with wizard, tabs and live preview`.

### Task 8: Safe verification and measurement

- [ ] **Step 1:** Disposable environment (Sandbox or second account, the owner's choice): full apply, keep, restore; export the touched keys before and after; expect zero differences. Any setting that does not work or restore on build 26300 is removed from Task 1's list.
- [ ] **Step 2:** Kill the engine during the countdown, restart, expect restored state.
- [ ] **Step 3:** Measure private memory and CPU for 10 idle minutes; write numbers to `docs/measurements.md`.
- [ ] **Step 4:** the owner's real account, one setting at a time, only after his yes; he checks that Vanguard and FACEIT start.
