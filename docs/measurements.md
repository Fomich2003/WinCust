# Measurements

## 2026-12-01, Windows Sandbox, release build of commit 47fc1ec, unsigned

`scripts/sandbox/check.ps1`: 21 checks passed, 0 failed.

- Starting the engine changed and saved nothing.
- All 8 settings were applied, and every value was back as before after: the 15 s countdown, "Return everything", killing the engine during the countdown and starting it again, and `--restore`. Absent values became absent again.
- Engine with both widgets enabled: 4.4 MB private memory, 0.004% CPU over 60 s (budget: 20 MB, 0.2%, 10 minutes).

Limits of this run:

- One 60 s sample instead of the planned 10 minutes.
- The check does not see pixels. It is not confirmed that the widgets were drawn while measured; if they were paused, the real numbers are higher.
- A fresh Sandbox user, not a real account, and not necessarily the same Windows build.
- GPU use, games and anti-cheats were not tested.

## 2026-12-01, hosted GitHub runner, release build of commit 1c300d3, unsigned

CI job `live` (`scripts/sandbox/check.ps1`): 30 checks passed, 0 failed.

- All 30 settings were available and applied; every compared value was back after the countdown, "Return everything", a killed engine, `--restore`, and switching from Games to Standard.
- All 6 widgets were drawn (their windows became visible).
- The window opened and showed the first wizard step, so the page loaded and reached the engine.
- Engine with all widgets: 5.5 MB private memory, 0.039% CPU over 60 s (budget: 20 MB, 0.2%, 10 minutes).

Limits: a server edition of Windows, one 60 s sample, nobody looked at the screen, no games, anti-cheats or GPU measurement.
