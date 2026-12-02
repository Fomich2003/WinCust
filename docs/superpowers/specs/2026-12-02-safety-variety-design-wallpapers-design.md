# Safety, more customization, design, animated wallpapers — design

Date: 2026-12-02. Status: waiting for approval.

## Why

Every user should be able to shape Windows to their taste easily, with more choice than today, in a window that
looks good and is clear. Above all, nothing a user picks, including "performance", may break Windows or touch
their files.

## Goals

1. Safety that a user can see and trust.
2. More settings and more variety, and an easier way to start.
3. A clearer, nicer window: app animations, a real logo.
4. Ready-made animated wallpapers in categories, drawn by WinCust itself.

Built and shipped in this order, one commit (or a few) per part, tests first as before.

## Non-goals

- No code inside other programs (no explorer.exe injection). Stage 3 stays separate.
- No video wallpapers and no downloaded wallpaper packs (licences, size).
- No settings that need admin rights, except the one restore-point button (UAC, user-initiated).
- No "debloat", no service changes, no deleting anything outside `%LOCALAPPDATA%\WinCust`.

## Anti-goals (a failure even if it works)

- Animated wallpaper costing noticeable GPU/CPU while a game or a maximized window is in front.
- A wallpaper window that covers the desktop icons.
- Any setting that can stop Windows from starting or lose a file.

## Approaches for animated wallpapers

| | Approach | Trade-off |
|---|---|---|
| **A (picked by him)** | WinCust draws scenes with code behind the desktop icons | Works without other apps, tiny, no licences. Uses the undocumented desktop-window trick Lively and Wallpaper Engine use; an update can make it stop showing (nothing else breaks). Most work. |
| B | Gallery of ready-made wallpapers played by Lively | Less code; needs Lively installed. |
| C | Video files | Tens of MB each, licences. Dropped. |

## Part 1 — Safety

- **Guarantees panel** in the Rollback tab: plain list of what WinCust never touches (files, drivers, services,
  Defender, updates, BIOS, Secure Boot, other accounts) and what it does (per-user settings with rollback).
- **Restore point button** ("Create a Windows restore point"): starts `WinCustEngine.exe --restore-point`
  elevated (UAC), which calls the documented `SRSetRestorePointW`. Clear results: done / System Protection is off
  (button opens `SystemPropertiesProtection.exe`) / Windows skipped it because one was made in the last 24 h.
  Offered before the first Games profile and before the first Apply, never forced. Text says it protects system
  settings and programs, not personal files (Windows never touches those anyway).
- **Safety check in CI** (`scripts/safety-lint`): fails the build if engine/shell code calls file-deleting or
  service/driver APIs outside the allowed data-folder helpers, or if a setting in the allowlist points outside
  HKCU / documented per-user calls.
- **Tray item "Return everything"** works even when the window does not open.
- Profiles keep their rule: Games only changes effects, widgets, power mode on AC and (new) mouse acceleration;
  never security features (Vanguard/FACEIT need them).

## Part 2 — More settings, easier start

New settings, all per-user, documented, each through the existing journal and rollback. Each is checked against
Microsoft docs while planning; anything not documented is dropped.

- **New tab "Mouse and keyboard"**: pointer speed, enhance pointer precision (acceleration), scroll lines,
  keyboard repeat delay and speed, Sticky Keys shortcut popup (the Shift x5 one).
- **Animations / visual effects** additions: cursor shadow, tooltip and list-box animations, smooth scrolling,
  ClearType, translucent selection, icon label shadows, taskbar animations.
- **Windows and desktop**: Snap assist and the Snap layouts flyout, desktop icons on/off, clipboard history,
  "End task" in the taskbar menu (Windows 11 23H2+).
- Settings that only apply after sign-out are marked so.
- **Quick setup** (first page of Ready-made looks, also offered at the end of the wizard): 4 questions —
  what is the PC for (games / study and work / creative / a bit of all), light or dark, minimal or everything in
  sight, smooth or fast. Builds a draft shown in the preview; nothing changes until Apply.
- **Search** over every setting (by name, in the current language), jumping to its tab.
- Translations for every new text in all six languages.

## Part 3 — Design, logo, app animations

- New logo: 3 options shown to him as mockups; he picks. Then `.ico` (16-256 px) for both exes and the tray,
  and the SVG in the window.
- Animations in the window: tab change, preview changes (taskbar icons sliding to the new place, theme
  cross-fade), buttons and toggles, countdown ring for the 15 s rollback, loading placeholders.
  All off when Windows "Animation effects" is off or the system asks for reduced motion.
- Clearer layout: grouped tab list with icons, one short explanation under each setting, consistent spacing.
- Built with the `impeccable` design guidance; checked with screenshots in the demo engine.

## Part 4 — Animated wallpapers

- **Scenes**, drawn with Direct2D, each with color variants, speed and density:
  Space (starfield, nebula drift), Nature (aurora, fireflies, rain, snow, waves), Neon (synthwave grid, falling
  code), Calm (gradient flow, bokeh, lava lamp), Seasons (falling leaves, snow). About 14 scenes.
- **Gallery** in the Wallpapers tab by category, live thumbnails animated in the window only while visible.
- **Placement**: one window behind the desktop icons per monitor. Windows 11 24H2+ layout (icons inside
  Progman) and the older WorkerW layout are both handled. After placing, WinCust checks that the icon window is
  above its own; if not, it removes its window and shows a static picture of the scene instead.
- **Pause** (0 frames drawn) when: a full-screen app or game runs, the desktop is covered by a maximized window,
  battery saver is on, the PC runs on battery (default; can be allowed at 15 fps), the session is locked,
  the display is off.
  At most 30 frames per second.
- **Rollback**: turning a scene on goes through the same Apply / 15 s / Keep flow; turning it off or Return
  everything removes the window and puts back the previous static wallpaper. If the engine stops, the window goes
  with it and the normal wallpaper is visible.
- Lives on its own thread in the engine (shared pause logic with the widgets, no extra exe for Smart App Control).
- **Measured** in the CI live job on the windows-2025 runner (24H2 layout): z-order check, frames while covered = 0,
  CPU while drawing. Numbers go to `docs/measurements.md`.

## Left to the builder

Exact scene math and parameters, file layout of the new code, icon set for tabs, wording of hints.

## Calls made by Claude (he can change them)

- Restore point is a button, not automatic.
- Mouse acceleration off joins the Games profile.
- Wallpaper renderer runs inside the engine, not as a separate program.
- 30 fps cap; on battery the scene pauses unless the user allows it.
- About 14 scenes in 5 categories.
