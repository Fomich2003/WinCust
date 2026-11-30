# WinCust

A light, reversible customization app for Windows 11. **Work in progress: there is no usable release yet.**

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

## License

[GPL-3.0](LICENSE). Bundled: [doctest](third_party/doctest/LICENSE.txt) and [nlohmann/json](third_party/nlohmann/LICENSE.MIT), both MIT.
