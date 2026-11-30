# WinCust: design of profiles (stage 2)

Status: **built on 2026-12-01** after the owner asked for all tabs to work. Left out for now: closing programs, automatic switching, FPS notes, background recording (no primary source). Profiles are compiled into the engine as C++ data, not JSON.
Labels: **[D]** = decided or said by the owner, **[C]** = builder's call, open to correction.

## 1. Intent

- **[D]** Profiles Standard / Games / Work: choosing one re-tunes Windows for that goal; Games means more FPS and well-set Windows.
- **[D]** Nothing may break Windows or security, and games and work must not be disturbed.
- **[D]** BIOS should change too. Stage 2 does not do that: BIOS stays read-only advice, automatic change is stage 6 and only where a vendor documents it.

## 2. Goals

1. A Profiles tab with the three profiles. Each shows exactly what it would change **before** Apply.
2. Same rules as stage 1: preview, Apply, 15 s auto-rollback, original snapshot, crash recovery.
3. **Standard returns every value a profile changed** to what it was before the first profile **[C]**.
4. Optional automatic switch: Games while a game from the user's list runs, back to the previous profile after it ends **[C]**. Off by default.
5. Before/after numbers: RAM in use, number of processes, and, when the user enters them, FPS from their game. WinCust promises no FPS gain.

### Non-goals

BIOS writes, overclocking, undervolting, drivers, services, registry "FPS tweaks" without a documented effect, killing processes, injecting into or reading games.

### Anti-goals

- Touching Defender, UAC, Windows Update, Secure Boot, TPM, VBS, HVCI (Vanguard may require them).
- Losing unsaved work by closing programs.
- A profile that cannot be undone completely.

## 3. What a profile changes

A setting ships only after it is verified to work **and** to restore on the test build; otherwise it is dropped.

| Setting | Standard | Games | Work | How | Evidence |
|---|---|---|---|---|---|
| Power mode on AC | as before | best performance | balanced | `PowerSetUserConfiguredACPowerMode`, read back with the Get function | [Microsoft](https://learn.microsoft.com/en-us/windows/win32/api/powrprof/nf-powrprof-powersetuserconfiguredacpowermode): Windows 11, only these three values, applies on AC, the system may override it |
| Game Mode | as before | on | as before | HKCU value, to be verified | [Microsoft](https://support.microsoft.com/en-us/windows/using-game-mode-on-your-pc-5c94107e-a537-206e-e9e9-20600523bc43): reduces background activity, effect depends on game and PC |
| Background game recording | as before | off | as before | HKCU value, to be verified | no primary source found yet; dropped if none is found |
| Windows animations | as before | off | as before | `SystemParametersInfo` | documented API; effect on FPS not claimed |
| WinCust widgets | as before | hidden | as before | our own windows | none needed |
| Programs from the user's list | nothing | asked to close | nothing | `WM_CLOSE` to their windows, only after a confirmation that names them | they may ask to save and may refuse; never terminated |

- Battery: Games applies the power mode only on AC, so the battery setting is never touched **[C]**.
- Notifications: not changed, no documented API was found for Do Not Disturb. Windows can do it itself; the tab explains where.
- The program list starts empty. Security software, anti-cheats, Explorer and Windows components cannot be added.

## 4. Approaches

1. **Extend the stage 1 engine (recommended).** A setting becomes "something with read, write, verify, restore"; registry values are one kind, power mode and animations are others. One journal, one rollback. Costs a careful change in tested code.
2. Separate profile service with its own journal. Stage 1 code stays untouched, but two rollbacks can disagree about the same PC.
3. Export and import whole power plans and registry files. Quick to write, but it overwrites things the user changed and cannot be undone exactly.

## 5. Architecture (approach 1)

- `ISetting`: `id`, `read()`, `write(value)`, `restore(snapshot)`, `isValid(value)`. Snapshot and journal formats get a `kind` field; stage 1 files without it are read as registry values.
- `profiles.json` is compiled in, like the BIOS rules. A profile is a list of setting ids and values.
- Automatic switch: the engine looks at the foreground window's program name when Windows reports a full-screen app. It opens no game process beyond asking its file name (`PROCESS_QUERY_LIMITED_INFORMATION`). If an anti-cheat objects, the feature is removed.
- Closing programs is a separate confirmed command, never part of the automatic switch, and not covered by rollback. The tab says so.

## 6. Testing

Unit tests for every setting kind against fakes and the test key; migration test for stage 1 snapshots; crash tests as in stage 1; full apply and restore in Windows Sandbox (power mode may not exist there: then it is checked in a second account); games check by the owner.

## 7. Order

Stage 2 starts after the stage 1 check in Windows Sandbox passed, because it changes the same rollback code **[C]**.
