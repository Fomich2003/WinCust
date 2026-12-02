# Code signing policy

**Status: not signed yet.** SignPath Foundation declined the first application (2026-12-02) because the project is not widely known yet; it may apply again later. Until it is accepted, all releases are unsigned and say so in their file name. Once accepted: Free code signing provided by [SignPath.io](https://signpath.io), certificate by [SignPath Foundation](https://signpath.org).

## What is signed

Only `WinCust.exe` and `WinCustEngine.exe`, built from this repository by the `Release` workflow on GitHub-hosted runners. Nothing built on a personal computer is signed. Third-party files are not signed by this project.

## Roles

- Committers and reviewers: [Fomich2003](https://github.com/Fomich2003)
- Approvers: [Fomich2003](https://github.com/Fomich2003)

Changes from anyone else are reviewed before they are merged. Every signing request is approved by hand. Everyone with a role must use multi-factor authentication on GitHub and SignPath.

## Privacy

This program will not transfer any information to other networked systems unless specifically requested by the user or the person installing or operating it. WinCust makes no network requests and has no telemetry. Its window uses the Microsoft Edge WebView2 Runtime that is part of Windows; the [Microsoft privacy statement](https://privacy.microsoft.com/privacystatement) applies to that runtime.

## Changes to the system

WinCust changes Windows settings of the current user, and only after the user presses **Apply**. The full list is in [`engine/core/settings.cpp`](../engine/core/settings.cpp). Every change goes back by itself after 15 seconds unless the user keeps it, and all original values can be returned at any time. Starting with Windows is off until the user turns it on.

## Removal

1. Right-click the WinCust tray icon and choose **Exit**.
2. Run `WinCustEngine.exe --remove`. It returns the original Windows settings, turns autostart off and deletes the WinCust data of the current user. If a setting was changed outside WinCust meanwhile, it changes nothing more and keeps the data, so nothing is lost; use **Return everything** in the app to decide.
3. Delete the WinCust folder.
