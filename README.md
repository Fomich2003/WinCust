# WinCust

**One light app to make Windows 11 your own — and to take every change back.**

WinCust brings taskbar, Start, Explorer, theme, animation and power settings, desktop widgets and wallpaper apps together in one window. You see each change in a preview first; Windows changes only when you press **Apply**, and goes back by itself after 15 seconds unless you keep it.

> Early version (0.2). Free and open source under GPL-3.0. Windows 11, x64.

## Download

[Releases](https://github.com/Fomich2003/WinCust/releases): unpack the zip anywhere and run `WinCust.exe`.

The files are **not code-signed yet**. The project is not widely known enough for free code signing from SignPath Foundation, so Windows Smart App Control blocks it and SmartScreen may warn. See the [code signing policy](docs/CODE_SIGNING_POLICY.md).

## What you can change

| Tab | What it does |
|---|---|
| Ready-made looks | Whole looks in one click, plus **My looks**: save your own, switch between them, share them as text |
| Taskbar | Icon position, search, Task View, button grouping, badges, flashing, clock seconds, show-desktop corner |
| Start | Layout, all pins, recent apps and files, suggestions |
| Explorer | File extensions, hidden files, compact view, check boxes, start page |
| Theme | Light or dark apps and system, transparency, accent color on the taskbar and title bars |
| Animations | Animations inside windows, minimize, menus, shadows, window dragging |
| Games and work | Game Mode, power mode, and profiles **Standard / Games / Work** that show every change before you switch |
| Widgets | Clock, CPU and memory, network, disks, battery, music, note, countdown, calendar. Pick a look for each like a skin; choose color, panel, font and size |
| Wallpapers | Finds Lively Wallpaper and Wallpaper Engine, opens them, or shows where to get them |
| My PC and BIOS | Reads the PC model, BIOS, memory and Secure Boot, and explains what could be better. It never changes the BIOS |
| Rollback | Returns every value WinCust ever changed |

## Safety

- Nothing changes on first launch. Every Apply is written to a journal first, so a crash or power loss is rolled back at the next start.
- No admin rights, no drivers, no services, no code inside other programs, no network requests, no telemetry.
- Defender, UAC, Windows Update, Secure Boot and virtualization-based security are never touched.
- Widgets pause in full-screen games, take no focus and let clicks through. They are drawn on the CPU only when something changes.
- Measured on a hosted Windows runner with all widgets on: about 5.5 MB of memory and under 0.1 % CPU. Details: [docs/measurements.md](docs/measurements.md).

## Remove it

Exit WinCust from the tray, run `WinCustEngine.exe --remove` (returns every setting, turns autostart off, deletes its data), then delete the folder.

## Privacy

No network requests and no telemetry. This program will not transfer any information to other networked systems unless specifically requested by the user. Buttons that open a store page or Windows Settings do exactly that and nothing else.

## Build it yourself

Requires Visual Studio 2026 with the C++ desktop workload, and Node.js 24.

```
scripts\test.cmd                 build and test the engine
cd ui && npm ci && npm test      test the window
npm run dev                      the window in a browser, with a demo engine
scripts\package.cmd              everything into out\WinCust
```

Tests use only `HKCU\Software\WinCust\Test`, temporary folders and a stand-in for system calls. Every push also runs a live check on a disposable Windows runner that applies every setting with the real programs and verifies the rollback.

| Folder | Content |
|---|---|
| `engine/` | C++20 engine: settings, journal and rollback, profiles, widgets, tray |
| `shell/` | The window: shows the page in WebView2 and talks to the engine |
| `ui/` | The page, React and TypeScript |
| `shared/` | Message protocol between them |
| `docs/` | Design, plans, measurements, code signing policy |

## Not yet

Taskbar transparency and blur, Start and Explorer styles, and new window animations need code that runs inside Windows. They are planned as a separate, opt-in stage with its own design.

## License

[GPL-3.0](LICENSE). Bundled: [doctest](third_party/doctest/LICENSE.txt) and [nlohmann/json](third_party/nlohmann/LICENSE.MIT), both MIT, and the Microsoft WebView2 loader (license in the release).
