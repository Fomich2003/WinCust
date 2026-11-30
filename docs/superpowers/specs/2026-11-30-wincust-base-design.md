# WinCust: design of the base (stage 1)

Status: **approved by Dmytro on 2026-11-30** (Windows 11 first).
Labels: **[D]** = decided or said by Dmytro, **[C]** = builder's call, open to correction.

## 1. Intent

- **[D]** One app to customize Windows instead of Windhawk, Rainmeter and TranslucentTB, for other people too, not only for Dmytro.
- **[D]** It must not break Windows or security, must use little RAM/CPU/GPU, and must not disturb games or work.
- **[D]** Right now: a base that really works and breaks nothing, so that the first launch cannot ruin Windows. Many more features come later.
- **[D]** Separate apps for Windows 11 and Windows 10.
- **[D]** On start the app recognizes the PC model and from that knows what to change in BIOS.
- **[D]** First launch, in this order: check for installed customization apps (Windhawk, Rainmeter and so on) and offer to remove them; then choose the language; then choose which Windows user it applies to.
- **[D]** Standard / Games / Work profiles that re-tune Windows and BIOS for the goal.

## 2. Roadmap

| Stage | Content | Injects code into Windows? |
|---|---|---|
| **1 (this document)** | Window, preview, Apply, snapshot and rollback, safe settings, two widgets, PC detection, read-only BIOS advisor | **No** |
| 2 | Profiles: Standard / Games / Work (Windows settings only) | No |
| 3 | Taskbar transparency/blur, then Start, notification and Explorer styles | Yes, off by default |
| 4 | Window animations and dock | Yes, off by default |
| 5 | Windows 10 app on the same core | Depends on module |
| 6 | Automatic BIOS changes, documented vendor interfaces only | No |

**[C]** Order and stage borders. Each later stage gets its own design and approval.

Taskbar transparency is in stage 3, not stage 1: his installed taskbar styler mod reaches the Windows 11 taskbar through
XAML Diagnostics inside Explorer. That is exactly the kind of risk the base must not take. Stage 1 therefore does **not**
replace TranslucentTB or Windhawk yet; it replaces his current Rainmeter clock.

## 3. Stage 1 goals

1. **Window** with tabs **[D]**: Ready-made looks, Taskbar, Widgets, My PC and BIOS, Rollback and safety. Settings sit next to a live preview of his desktop (his wallpaper, approximate, not a real copy).
2. **Preview first** **[D]**: changes show in the preview at once; real Windows changes only after **Apply**.
3. **Auto-rollback** **[C]**: after Apply, 15 seconds to press Keep, otherwise everything goes back.
4. **Safe settings** **[C]** (current user only, no admin): app and system light/dark mode, transparency effects on/off, accent color on the taskbar on/off, taskbar alignment, seconds in the clock, Task View button, search box mode, wallpaper.
   A setting ships only after it is verified to work and to restore on build 26300; one that fails is removed from the list.
5. **Widgets**: clock (size, date, position by drag) and CPU/RAM meter.
6. **My PC and BIOS advisor**: section 7.
7. **Ready-made looks**: at least three, built only from the settings and widgets above.
8. **First launch wizard**: section 6a.

### Non-goals for stage 1

Code injection, drivers, services, profiles, taskbar blur, window animations, BIOS writes, third-party mods, Rainmeter `.rmskin` import, Windows 10, auto-update, code signing, telemetry.

### Anti-goals (failure even if it works)

- Any change that cannot be undone, or a first launch that changes anything.
- Touching Defender, UAC, Windows Update, Secure Boot, TPM, VBS or HVCI.
- Opening, injecting into or reading the memory of other processes, games included.
- Restarting Explorer or the PC without the user pressing a button.

## 4. Constraints

- Windows 11 x64, per-user, `asInvoker`; no admin rights for anything except the optional restart into firmware.
- Test PC: Acer Aspire A715-76G, Windows 11 Pro 26H2 build 26300, 16 GB RAM. Vanguard, FACEIT AC and EAC are installed.
- Baseline private memory, measured idle: Windhawk 4.4 MB + Rainmeter 8.2 MB + TranslucentTB 29.7 MB = 42.3 MB.
- Budget **[C]**: engine with both widgets at most 20 MB private memory and 0.2% CPU averaged over 10 idle minutes; no redraw when nothing changed; the UI process is fully gone after its window closes. Measured before stage 1 is called done.
- Code is our own. Windhawk and TranslucentTB are GPL-3.0, Rainmeter is GPL-2.0: no code is copied from them.

## 5. Approaches considered

1. **Own C++ engine + React window in WebView2 (picked).** Small background process; the window is React, which Dmytro knows; closing it frees its memory. Costs: we write the engine, and the open window uses more RAM than a native one.
2. Own C++ engine + C# window (WPF/WinUI). Probably lighter while open (not measured), but a new language and UI stack for him.
3. Fork Windhawk with our own window. Ready injection engine, but GPL-3.0 (source must be published) and it starts from injection, which the base must avoid.

Electron for everything was dropped: too heavy to keep in the background. Dmytro asked for the base after approach 1 was recommended twice and raised no objection; it counts as **[C]** until he approves this document.

## 6. Architecture

```
WinCust.exe (React in WebView2, only while open)
      | named pipe, current user only, JSON
WinCustEngine.exe (C++, tray, always on if the user enables autostart)
      |- Settings   allowlisted setting definitions: read / write / verify
      |- Snapshots  original values, journal, restore
      |- Widgets    layered windows, Direct2D
      |- PcInfo     model, BIOS, RAM, Secure Boot (read only)
      `- Advisor    rules -> BIOS steps
```

- **The UI cannot name a registry path.** It sends setting ids; the engine maps ids to a compiled-in list and rejects the rest, wrong types and out-of-range values.
- The pipe grants access to the current user only and rejects remote clients. One engine instance per session.
- WebView2 loads only local packaged files; navigation elsewhere, new windows, downloads and dev tools are blocked in release; strict CSP. No network requests at all.
- Settings file: `%LOCALAPPDATA%\WinCust\config.json`; snapshots in `%LOCALAPPDATA%\WinCust\snapshots`. All writes go to a temp file and are then swapped in. A corrupt config falls back to defaults and is kept as `.bad`.
- Autostart is off until the user enables it.

### Apply and rollback

1. Before the first write, save the **original** snapshot (value, type, or "absent"). It is never overwritten.
2. Before each Apply, write a journal entry with the previous values and mark it pending.
3. Write, read back, notify Windows. Any mismatch restores that Apply at once and shows which setting failed.
4. Start the 15 s timer in the **engine**, so closing or crashing the UI still rolls back.
5. Keep clears the pending mark. Timeout or Undo restores.
6. A pending journal found at engine start (crash, power loss) is restored before anything else runs.
7. "Return everything" restores the original snapshot; values that were absent are deleted again. The same is available as `WinCustEngine.exe --restore`, without the UI.
8. If a value was changed outside WinCust since our last Apply, restore lists it and asks before overwriting.

### Widgets

- Own windows at desktop level, click-through except in edit mode, never take focus, hidden from Alt+Tab.
- The clock redraws once per minute (once per second only if seconds are on); CPU/RAM every 2 seconds.
- Drawing and timers stop while a full-screen app or game is in front, the session is locked, or the display is off.
- Positions are stored per monitor and pulled back on screen when a monitor disappears. Per-monitor DPI aware.

## 6a. First launch wizard

Steps **[D]**: apps -> language -> user -> main window. Every step can be skipped or repeated later from settings. Nothing in Windows changes by itself.

1. **Apps.** Reads the uninstall registry keys and the current user's Store packages without admin and matches a known list. Found on the test PC: Windhawk 1.7.3, Rainmeter 4.5.28, TranslucentTB 2026.2.0.0, Wallpaper Engine (Steam).
   - Per app: **Keep**, **Remove**. Default is Keep **[C]**; nothing is preselected for removal.
   - Shows what is lost: stage 1 replaces only the Rainmeter clock, so for Windhawk, TranslucentTB and Wallpaper Engine it says "WinCust cannot do this yet, better keep".
   - Remove starts the app's own uninstaller after a confirmation (Windows shows UAC if needed). WinCust never uninstalls silently, never deletes app files or settings itself, and re-checks afterwards instead of assuming success. A shown uninstall command is taken only from the registry entry of a known app; Store apps go through Windows app settings.
   - Removal **cannot be undone by our rollback**; the wizard says so and points to backing up Rainmeter skins and Windhawk settings first.
   - Conflict warning: in stages 3-4, a module stays off while an app that edits the same part of Windows is running.
2. **Language.** Ukrainian and English in stage 1 **[C]**. The first screens use the Windows display language if it is one of these, else English (the test PC is en-US), with a language switch visible in the corner.
3. **User.** Lists the Windows accounts and marks the current one. Stage 1 applies to the **current user only** **[C]**; choosing another account shows "sign in to that account and open WinCust there". Writing into another user's registry needs admin and can damage their profile. Each account gets its own settings and snapshot. The test PC has 3 enabled local accounts.

## 7. My PC and BIOS advisor (read only)

- Reads without admin: manufacturer, model, board, BIOS version and date, firmware type, Secure Boot state, RAM size, module count and speed, CPU, GPUs, refresh rate, power plan. Verified readable on the test PC: Acer, Aspire A715-76G, BIOS V1.57 dated 2026-05-28, UEFI, Secure Boot on, 2x8 GB at 3200.
- A local JSON rule base maps detected facts to advice. Rule = condition, what to change, why, risk, menu path, source link. A rule without a source is not shipped. Model-specific paths only for models we have a source for; otherwise generic wording that says the menu may differ.
- Shows each item as "already good", "can be improved" or "could not read". It never guesses a value.
- "Restart into BIOS" is shown only on UEFI, asks for confirmation, then for UAC if Windows requires it.
- **No BIOS write code exists in stage 1.** The undocumented Acer classes found on the test PC are not called.
- **Disagreement to settle here:** Dmytro asked for BIOS to be changed by code. Stage 1 recognizes the PC and says what to change; automatic change is stage 6 and only where the vendor documents it. On his Acer no public documentation was found, so there it stays guided steps.

## 8. Testing

- Unit tests for the allowlist, snapshot, journal and advisor rules, run against a throwaway `HKCU\Software\WinCust\Test` key and temp folders, never real settings.
- Crash tests: kill the engine between every pair of steps 1-5 and check the restored state.
- First run that touches real settings happens in a disposable Windows 11 environment. Windows Sandbox is not enabled on the test PC; enabling it is a system change, so ask first. Without it: a second local Windows user account, created by Dmytro.
- Only then on his real account, one setting at a time, after a registry export and with a restore point if he agrees.
- Compare settings before and after a full apply + restore: zero differences.
- Games check: Vanguard/FACEIT start normally with the engine running; done by Dmytro, not automated.
- Wizard: tested with fake uninstall entries under the test key; no real app is uninstalled by a test.
- Memory, CPU and GPU measured against the budget and reported as numbers.

## 9. Tools and repo

- Visual Studio Community with the C++ desktop workload (free for individuals; Build Tools alone need a VS license for closed-source code), Windows SDK, CMake, WebView2 SDK. Installed only after approval; several GB, C: has 27 GB free.
- UI: React + TypeScript + Vite.
- Layout: `engine/`, `ui/`, `shared/` (message schema, setting ids), `rules/` (BIOS advice), `docs/`.
- Git-ignored: `.superpowers/`, `.impeccable/`, `bin/`, build output.

## 10. Left to the builder

Exact visual design (from the approved mockup idea: tabs, settings, live desktop), C++ test framework, JSON library, message format, tray menu wording, look names. Interface language: Ukrainian first, texts kept in one file so others can be added **[C]**. Price and public license are not decided and do not affect stage 1.
