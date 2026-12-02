# WinCust

A light, reversible customization app for Windows 11. **Early version: expect rough edges.**

## Download

[Releases](https://github.com/Fomich2003/WinCust/releases). The files are not signed yet: the project is not widely known enough for free code signing from SignPath Foundation yet (see the [code signing policy](docs/CODE_SIGNING_POLICY.md)). Until it is accepted, Smart App Control may block them.

## Principles

- Nothing changes on first launch. Windows changes only after **Apply**, and goes back by itself unless you confirm within 15 seconds.
- The original values are saved before the first change and can be restored, also after a crash.
- No admin rights, drivers, services, telemetry or network requests. The current stage injects no code into other processes.
- Defender, UAC, Windows Update, Secure Boot and virtualization-based security are never touched.

## Layout

| Folder | Content |
|---|---|
| `engine/` | C++20 engine: settings, snapshots, rollback |
| `ui/` | React window |
| `shell/` | Program that shows the window (WebView2) |
| `shared/` | Message protocol between them |
| `docs/` | Design and plan |

## Development

Requires Visual Studio with the C++ desktop workload, and Node.js 24.

```
scripts\test.cmd            build and test the engine
cd ui && npm ci && npm test test the window
npm run dev                 open the window in a browser with a demo engine
```

The tests use only `HKCU\Software\WinCust\Test` and temporary folders.

## What it changes, and removal

WinCust changes Windows settings of the current user only (theme, taskbar, Start, Explorer, animations, power mode and Game Mode), and only after **Apply**. It can show widgets on the desktop. It never changes the BIOS; it only reads and explains.

To remove it: exit it from the tray, run `WinCustEngine.exe --remove`, delete the folder. Details: [code signing policy](docs/CODE_SIGNING_POLICY.md).

## Code signing policy

Releases are **not signed yet**, so Windows Smart App Control may block them. SignPath Foundation declined the first application because the project is new; it may apply again later. Roles, privacy and what will be signed: [docs/CODE_SIGNING_POLICY.md](docs/CODE_SIGNING_POLICY.md).

## Privacy

No network requests and no telemetry. This program will not transfer any information to other networked systems unless specifically requested by the user.

## License

[GPL-3.0](LICENSE). Bundled: [doctest](third_party/doctest/LICENSE.txt) and [nlohmann/json](third_party/nlohmann/LICENSE.MIT), both MIT.
