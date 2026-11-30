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
