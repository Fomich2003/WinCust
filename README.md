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
| Wallpapers | Finds Lively Wallpaper and Wallpaper Engine, opens them, or shows where to get them. Without them, set your own JPG, PNG or BMP picture, with the same 15-second rollback |
| Music | Pick a country: its Apple Music top 10 and two popular radio stations. A song opens in Spotify if it is installed, otherwise on YouTube. Off until you allow it |
| Preview | Shows your real wallpaper under the draft taskbar, Start and widgets. Live wallpapers and open windows are not shown |
| Languages | Ukrainian, English, Polish, German, Spanish, French |
| My PC and BIOS | Reads the PC model, BIOS, memory and Secure Boot, and explains what could be better. It never changes the BIOS |
| Rollback | Returns every value WinCust ever changed |

## Safety

- Nothing changes on first launch. Every Apply is written to a journal first, so a crash or power loss is rolled back at the next start.
- No admin rights, no drivers, no services, no code inside other programs, no telemetry. No network requests, except in the Music tab after you allow it.
- Defender, UAC, Windows Update, Secure Boot and virtualization-based security are never touched.
- Every call that deletes, moves or writes the registry carries a reviewed reason; CI fails on any new one without it (`scripts/safety-lint.mjs`).
- An optional Windows restore point (UAC) is offered once, before your first change.
- Widgets pause in full-screen games, take no focus and let clicks through. They are drawn on the CPU only when something changes.
- Measured on a hosted Windows runner with all widgets on: about 5.5 MB of memory and under 0.1 % CPU. Details: [docs/measurements.md](docs/measurements.md).

## Remove it

Exit WinCust from the tray, run `WinCustEngine.exe --remove` (returns every setting, turns autostart off, deletes its data), then delete the folder.

## Privacy

No telemetry. This program will not transfer any information to other networked systems unless specifically requested by the user. Buttons that open a store page or Windows Settings do exactly that and nothing else.

The Music tab is the only part that goes online, and only after you press **Allow and load**. It then downloads, over HTTPS:

- `rss.marketingtools.apple.com`: the Apple Music "most played" chart of the country you chose.
- `all.api.radio-browser.info` (and its mirrors): the most voted stations of that country.

Only the country code is sent, plus what every HTTPS request carries (your IP address). **Stop going online** turns it off again. Spotify does not publish its charts for apps like this one, so the chart comes from Apple Music. Clicking a song only searches for it on YouTube or in Spotify; WinCust does not play music itself.

Your own wallpaper is copied to `%LOCALAPPDATA%WinCustwallpapers`, and the preview keeps a small copy of the current wallpaper in `%LOCALAPPDATA%WinCustpreview`. Both are deleted by `--remove`. If you used a slideshow or Windows Spotlight, Rollback brings back the picture that was showing, not the slideshow.

Translations other than Ukrainian and English were made with AI help; corrections are welcome.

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
