# UI to engine protocol

One JSON object per line, UTF-8, at most 64 KB. Every request has an integer `id` and a `cmd`; the reply repeats the `id` and has `ok`. A failed reply has `error`.

| cmd | Request fields | Reply fields |
|---|---|---|
| `getState` | | `settings` (id -> `value` or null, `min`, `max`, `available`), `pending`, `secondsLeft`, `rollbackProblem` |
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
| `restartToFirmware` | `confirm: true` | |

The UI sends setting ids only. The engine rejects unknown ids, wrong types and out-of-range values, and owns the 15 second countdown. While `pending` is true the UI polls `getState`.
