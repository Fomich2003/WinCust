# Part 1 — Safety Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make WinCust's safety visible and add a user-started Windows restore point, plus a CI check that keeps
dangerous calls out of the code.

**Architecture:** The engine starts itself elevated (`--restore-point`, UAC) and tracks the child's exit code on a
background thread; the window reads the state from `getState`. The Rollback tab gets a guarantees panel and the
restore-point section; the first change ever offers a restore point once. A Node script fails CI on any
delete/move/registry-write/service call that is not marked as reviewed.

**Tech Stack:** C++20 (Win32, `SRSetRestorePointW` from srclient.dll), React 19 + TypeScript, Vitest, doctest, Node 24.

**Spec:** `docs/superpowers/specs/2026-12-02-safety-variety-design-wallpapers-design.md` (Part 1)

## Global Constraints

- No admin rights except the one restore-point button (UAC, user-initiated).
- No "debloat", no service changes, no deleting anything outside `%LOCALAPPDATA%\WinCust`.
- Restore point is a button, not automatic; offered before the first change, never forced.
- Text says a restore point protects system settings and programs, not personal files.
- Every new text in all six languages: uk, en, pl, de, es, fr (`ui/src/i18n/*.json`, same keys).
- Tests touch only `HKCU\Software\WinCust\Test`, temp folders and `FakeSystem`. Never run WinCust itself on the user's PC.
- Already done before this plan: tray item "Return everything" (`engine/app/main.cpp:126`).

## Review Focus

- UAC prompt cancelled → state `cancelled`, never stuck on `waiting` (Task 1 test with a start hook that fails).
- Button pressed twice while waiting → one child only, second call replies `ok:false, error:"busy"` (Task 1).
- Widget-only save (no Windows settings) → no restore-point offer, it changes nothing in Windows (Task 2).
- Games profile as the very first change → the same offer as Apply (Task 2).
- A new delete call added without review → CI fails with file:line (Task 3 self-test).

---

### Task 1: Restore point in the engine

**Files:**
- Create: `engine/app/restore_point.h`, `engine/app/restore_point.cpp`
- Modify: `engine/core/engine_service.h` (hooks), `engine/core/engine_service.cpp` (command, getState),
  `engine/app/main.cpp` (`--restore-point`, hooks), `engine/app/system_actions.cpp` (`openLink`), `CMakeLists.txt`,
  `shared/protocol.md`, `.github/workflows/ci.yml` (live job)
- Test: `engine/tests/protocol_test.cpp`

**Interfaces:**
- Produces (engine core):
  - `EngineService::Hooks::startRestorePoint : std::function<bool()>` — default returns false.
  - `EngineService::Hooks::restorePointState : std::function<std::string()>` — default `"idle"`.
  - Command `restorePoint` → `{ok:true}` when started; `{ok:false,error:"busy"}` when state is `waiting`;
    `{ok:false,error:"failed"}` when the hook returns false.
  - `getState` reply gains `"restorePoint": <state>`; states: `idle | waiting | done | off | failed | cancelled`.
- Produces (app):
  - `int createRestorePoint();` — runs in the elevated child; exit codes `0` done, `3` System Protection off or
    System Restore missing, `1` failed.
  - `class RestorePointRunner { public: bool start(); std::string state() const; };` — `start()` uses
    `ShellExecuteExW` with verb `runas`, own exe path, parameters `--restore-point`, `SEE_MASK_NOCLOSEPROCESS`;
    `ERROR_CANCELLED` → state `cancelled`, returns true (the request was handled). A detached thread waits for the
    process and maps the exit code (0 → done, 3 → off, else failed). Guarded by a mutex.
  - `openLink("system-protection")` opens `<System32>\SystemPropertiesProtection.exe` (full path from
    `GetSystemDirectoryW`).

- [ ] **Step 1: Write the failing tests** in `protocol_test.cpp`:

```cpp
TEST_CASE("a restore point is started once and its state is reported") {
    // Fixture hooks: startRestorePoint counts calls and sets state = "waiting"; restorePointState returns state.
    CHECK(f.send(R"({"id":1,"cmd":"getState"})").at("restorePoint") == "idle");
    CHECK(f.send(R"({"id":2,"cmd":"restorePoint"})").at("ok") == true);
    CHECK(f.send(R"({"id":3,"cmd":"restorePoint"})").at("error") == "busy");
    CHECK(starts == 1);
    state = "cancelled";
    CHECK(f.send(R"({"id":4,"cmd":"getState"})").at("restorePoint") == "cancelled");
}
TEST_CASE("a restore point that cannot start says so") {
    // startRestorePoint returns false
    CHECK(f.send(R"({"id":1,"cmd":"restorePoint"})").at("error") == "failed");
}
```

- [ ] **Step 2: Run** `scripts\test.cmd` — Expected: the two new cases fail (unknown command / missing field).
- [ ] **Step 3: Implement** the hooks, command and `getState` field; then `restore_point.{h,cpp}` following
  Microsoft's "Calling SRSetRestorePoint" sample: `CoInitializeEx` + `CoInitializeSecurity`, `LoadLibraryExW`
  of `srclient.dll` with `LOAD_LIBRARY_SEARCH_SYSTEM32` (missing → 3), `SRSetRestorePointW` with
  `BEGIN_SYSTEM_CHANGE`/`MODIFY_SETTINGS`, description `L"WinCust"`, then `END_SYSTEM_CHANGE` with the sequence
  number; `nStatus == ERROR_SERVICE_DISABLED` → 3. In `main.cpp`, `--restore-point` returns
  `createRestorePoint()` before the mutex and the data folder are touched. Wire the hooks to one
  `RestorePointRunner`. Add `system-protection` to `openLink`.
- [ ] **Step 4: Live check** in `ci.yml` `live` job: run `WinCustEngine.exe --restore-point` (the runner is
  admin, Server has no System Restore) and accept exit code 0 or 3; anything else fails.
- [ ] **Step 5: Run** `scripts\test.cmd` — Expected: all pass; `reg query HKCU\Software\WinCust` finds nothing.
- [ ] **Step 6: Commit** `Add a Windows restore point started by the user`.

### Task 2: Guarantees panel and restore point in the window

**Files:**
- Modify: `ui/src/pages/Safety.tsx`, `ui/src/App.tsx`, `ui/src/engine.ts` (`EngineState.restorePoint?: string`,
  `Config.restoreOffered: boolean`), `ui/src/testing.ts`, `ui/src/demoEngine.ts`, `ui/src/i18n/*.json`,
  `ui/src/styles.css`, `engine/core/config.{h,cpp}` (`bool restoreOffered = false`, read with `readBool`, saved)
- Create: `ui/src/RestoreOffer.tsx`
- Test: `ui/src/Safety.test.tsx` (create), `engine/tests/apply_test.cpp` (config round trip)

**Interfaces:**
- Consumes: command `restorePoint`, `getState.restorePoint`, `openLink` id `system-protection` (Task 1).
- Produces: `RestoreOffer({ onCreate, onSkip, t })` — a `role="dialog"` panel with two buttons.
- Text keys (en values fixed here; other languages translated):
  `guaranteesTitle` "What WinCust never touches",
  `guarantees` list items `guaranteeFiles` "Your files: nothing is deleted or moved outside WinCust's own folder",
  `guaranteeSystem` "Drivers, services, Defender, Windows Update, BIOS and Secure Boot",
  `guaranteeAccounts` "Other user accounts", `guaranteeRollback` "Every change has a 15-second rollback and can be returned later",
  `restorePointTitle` "Windows restore point", `restorePointText` "A restore point lets Windows go back to today's system settings and programs. It does not touch personal files. Windows makes at most one a day.",
  `restorePointCreate` "Create a restore point", `restorePointWaiting` "Waiting for Windows…",
  `restorePointDone` "Restore point created.", `restorePointOff` "System Protection is off on this PC.",
  `openProtection` "Open System Protection", `restorePointFailed` "Windows could not create a restore point.",
  `restorePointCancelled` "Cancelled. Nothing was changed.",
  `restoreOfferText` "This is your first change. Create a Windows restore point first?",
  `restoreOfferCreate` "Create a restore point first", `restoreOfferSkip` "Continue without it".

- [ ] **Step 1: Write the failing tests** in `Safety.test.tsx` (setup like `Desktop.test.tsx`):
  - Rollback tab shows heading "What WinCust never touches" and the four guarantees.
  - "Create a restore point" sends `restorePoint`; with `getState.restorePoint` = `off` the text
    "System Protection is off on this PC." and button "Open System Protection" (sends `openLink {id:'system-protection'}`) appear;
    `done` / `failed` / `cancelled` show their texts.
  - First Apply with `restoreOffered:false` shows the dialog and does not send `apply`; "Continue without it" sends
    `apply` and saves `restoreOffered:true`; a second Apply shows no dialog.
  - "Create a restore point first" sends `restorePoint`, saves `restoreOffered:true`, does not send `apply`.
  - Switching to the Games profile first shows the same dialog.
  - A widget-only save never shows the dialog.
  - Engine: `Config` round trip keeps `restoreOffered == true`; a non-bool value reads as false.
- [ ] **Step 2: Run** `npx vitest run` and `scripts\test.cmd` — Expected: the new tests fail.
- [ ] **Step 3: Implement.** `App` keeps the pending action (`apply` payload or profile id) while the dialog is open;
  both buttons save `restoreOffered:true` through `saveConfig`. Safety tab polls `getState` every 2 s only while
  the state is `waiting`. Add all keys to the six JSON files (the language test in `Desktop.test.tsx` checks it).
- [ ] **Step 4: Run** `npx vitest run`, `npx tsc -b`, `scripts\test.cmd` — Expected: all pass.
- [ ] **Step 5: Commit** `Show WinCust's guarantees and offer a restore point before the first change`.

### Task 3: Safety check in CI

**Files:**
- Create: `scripts/safety-lint.mjs`
- Modify: every line it flags (add a `// safety: <reason>` comment), `.github/workflows/ci.yml` (ui job step
  `node ../scripts/safety-lint.mjs`), `README.md` (one line under Safety), `engine/tests/settings_test.cpp`

**Interfaces:**
- `node scripts/safety-lint.mjs` → exit 0, or exit 1 printing `path:line: <token> needs a "// safety:" reason`.
- `node scripts/safety-lint.mjs --self-test` → exit 0 when the checker flags a sample unmarked line and passes a
  marked one.
- Scans `engine/**` and `shell/**` `.cpp`/`.h`, skipping `engine/tests/**`.
- Tokens: `DeleteFile`, `RemoveDirectory`, `remove_all`, `filesystem::remove`, `MoveFileEx`, `SHFileOperation`,
  `IFileOperation`, `RegSetValueEx`, `RegSetKeyValue`, `RegCreateKeyEx`, `RegDeleteValue`, `RegDeleteKeyValue`,
  `RegDeleteTree`, `RegDeleteKey`, `OpenSCManager`, `CreateService`, `ChangeServiceConfig`, `DeleteService`,
  `ControlService`, `NtLoadDriver`, `bcdedit`, `powercfg`, `InitiateShutdown`, `ExitWindowsEx`.

- [ ] **Step 1: Write the self-test** inside the script (sample `DeleteFileW(p);` flagged,
  `DeleteFileW(p);  // safety: own temp file` passes) and a doctest:
  `TEST_CASE("every registry setting lives under HKCU Software")` — each `SettingDef` with kind `Registry` has a
  `subkey` starting with `L"Software\\"`; others have an empty subkey.
- [ ] **Step 2: Run** `node scripts/safety-lint.mjs` — Expected: exit 1 listing today's unmarked lines
  (autostart, apply, atomic_file, config, profiles, registry, desktop_image, engine_service, main `--remove`,
  restore_point).
- [ ] **Step 3: Mark each line** with a one-line reason (e.g. `// safety: WinCust's own journal file`); change no
  behaviour.
- [ ] **Step 4: Run** the lint, `--self-test`, `scripts\test.cmd` — Expected: exit 0 and all tests pass.
- [ ] **Step 5: Commit** `Fail CI on unreviewed delete, registry-write and service calls`.
