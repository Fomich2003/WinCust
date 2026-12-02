# UI to engine protocol

One JSON object per line, UTF-8, at most 64 KB. Every request has an integer `id` and a `cmd`; the reply repeats the `id` and has `ok`. A failed reply has `error`.

| cmd | Request fields | Reply fields |
|---|---|---|
| `getState` | | `settings` (id -> `value` or null, `min`, `max`, `available`), `pending`, `secondsLeft`, `rollbackProblem`, `restorePoint` |
| `apply` | `values` (setting id -> integer), `config` (optional: widgets that go back with the settings) | `secondsLeft`; on failure `failedId` |
| `keep`, `undo` | | |
| `restoreAll` | `overwriteOutside` (bool, optional) | `changedOutside`, `failed` |
| `profiles` | | `active`, `profiles` (`id`, `changes`: setting id -> `from`, `to`) |
| `applyProfile` | `profile` (standard, games, work) | `secondsLeft`; 0 when nothing in Windows had to change |
| `getConfig` | | `config`, `autostart` |
| `setConfig` | `config`, `autostart` (bool, optional) | |
| `editWidgets` | `on` (bool): widgets can be dragged; ends when the UI disconnects | |
| `installedApps` | | `apps` (`id`, `name`, `version`, `replaced`) |
| `uninstallApp` | `app` (known id), `confirm: true` | |
| `accounts` | | `accounts` (`name`, `current`) |
| `pcInfo` | | `pc` (facts, null when not readable) |
| `advice` | | `advice` (`id`, `status`: good, improve, unknown; `source`) |
| `wallpaperApps` | | `apps` (`id`, `name`, `installed`, `getLink`) |
| `openWallpaperApp` | `app` (wallpaperengine, lively) | |
| `openLink` | `link` (lively-get, wallpaper-engine-get, windows-wallpaper) | |
| `setWallpaper` | `path` (sent by the window program after its own file dialog; the page sends `pickWallpaper`) | `secondsLeft` |
| `desktopPreview` | | writes a small copy of the wallpaper for the window: `version`, `aspect` |
| `music` | `country` (from the fixed list; only after the user allowed online music) | `songs` (`artist`, `title`), `stations` (`name`), `spotify` |
| `openSong`, `openStation` | `index` in the last list | |
| `restorePoint` | `window` (added by the window program) | starts Windows PowerShell (System32) elevated with a fixed restore point command, never WinCust's own exe; `busy` while one runs. Its state (`idle`, `waiting`, `done`, `off`, `failed`, `cancelled`) is in `getState.restorePoint` |
| `restartToFirmware` | `confirm: true` | |

The UI sends setting ids only. The engine rejects unknown ids, wrong types and out-of-range values, and owns the 15 second countdown. While `pending` is true the UI polls `getState`.
