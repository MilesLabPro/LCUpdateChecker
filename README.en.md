<div align="center">
  <img width="240" height="240" src="./assets/icon.png" alt="LCUpdateChecker">
</div>

<div align="center">
  <h1><b>LCUpdateChecker</b></h1>
  <p><i>Update checker for apps installed in LiveContainer · In-app downloading · Desktop pet reminder</i></p>
</div>

<div align="center">

[![Release](https://img.shields.io/github/v/release/githubdulong/LCUpdateChecker?style=for-the-badge&label=Release&color=2F7BFF)](https://github.com/githubdulong/LCUpdateChecker/releases/latest)
[![Platform](https://img.shields.io/badge/Platform-iOS%2015%2B%20%7C%20LiveContainer-4F93FF?style=for-the-badge)](https://github.com/LiveContainer/LiveContainer)
[![License](https://img.shields.io/github/license/githubdulong/LCUpdateChecker?style=for-the-badge&label=License&color=22C55E)](./LICENSE)

</div>

<p align="center"><a href="./README.md">简体中文</a> · <b>English</b></p>

## Introduction

LCUpdateChecker is an update-checking tweak (unsigned `dylib`) that runs inside **LiveContainer**. It reads the apps installed in LiveContainer and compares their versions against AltSources, GitHub Releases, or local IPA / local source JSON files. When updates are available, it shows icon badges, system notifications, and a desktop pet, and can download an IPA inside the tweak and hand it to LiveContainer for installation.

The tweak also checks its own updates: it looks at the latest GitHub Release of `githubdulong/LCUpdateChecker` and flashes the desktop pet in red when a new version is available; in Settings, use “Check Tweak Update” → “Download & Auto-Replace”, then sign and restart LiveContainer to finish upgrading.

## Features

### Update Detection

- Detects updates for apps installed inside LiveContainer.
- **Three detection sources**:
  - **Installed source URLs**: reads the AltSource JSON files added in LiveContainer and matches versions by exact `bundleId`;
  - **Global GitHub**: searches GitHub Releases by app name and filters candidates strictly before matching repositories;
  - **Local IPA and local source JSON**: compares versions using local IPA files or local source JSON files.
- **Card-style Settings UI**: light gray background with white rounded group cards; each section title and short description sit above its card. Settings are grouped into Quick, Updates, Detection, GitHub, Desktop Pet, Notifications, and Diagnostics & About, with related items together; switches are right-aligned and detection scope / badge style use segmented controls.
- **Enhanced detection**:
  - **Exact bundleId reverse lookup on GitHub**: searches repository descriptions with the real `bundleId` first, then falls back to progressively broader name queries, so apps with Chinese names can also be matched;
  - **Repository extraction from bundle metadata**: extracts `owner/repo` from link fields in `Info.plist` / `LCAppInfo.plist`; a clear in-bundle link is bound automatically as a high-confidence match;
  - **Five built-in source aggregation**: adds SideStore Community, AltGallery, CyPwn, Quantum Source++, and WuXu by default; can be disabled in Settings;
  - **Confidence tiers**: a top candidate scoring ≥100 and leading the runner-up by ≥25 is auto-bound and checked in the same run; the rest stay pending confirmation to prevent same-name mismatches.
- **Strict GitHub candidate filtering**: a candidate must match the app name, show iOS signals, and provide an installable asset (IPA / TIPA, etc.) in its Release, reducing false matches from apps with the same name.
- **Candidate binding management**: confirm candidates one by one, bind the best candidate for all pending apps, bind manually with `owner/repo` or a repository URL, unbind a single app, or clear all bindings and re-match.
- **Optional GitHub Token**: you can supply your own token, stored in the local Keychain, with token validation and remaining-quota lookup. Anonymous quota is used when no token is set.
- **Automatic checks**: intervals of 1 / 3 / 6 / 12 / 24 hours or manual only; checks run on launch, when returning to the foreground, and on scheduled wakeups (limited by iOS; no persistent background execution).
- **Progress and result summary**: an immediate check shows live progress, then summarizes updatable apps, pending candidates, elapsed time, and errors.
- **Result cache and invalidation**: detection results and candidates are cached locally; after overwriting an app with a newer version, the tweak validates the installed version, immediately clears stale update prompts and badges, and shows the live version in details.

### Stale Prompts Clear Automatically

- After installing a new version over an old one, launch, list refresh, and badge redraw validate the installed version; when the local version is ≥ the cached `latestVersion`, the update entry and red dot / badge are removed immediately.
- Update details and the badge menu read the live local version instead of a stale cached version.
- Fixed the new-version pill rendering `vv1.3.4` when `latestVersion` already includes a `v` prefix.
- If a brief stale item remains after overwriting an app, restart LiveContainer or tap “Check Now” once to refresh.

### Badges and Update Actions

- Shows an **iOS-style red-dot badge** on the top-right corner of LiveContainer app icons, or switch to a **new-version pill**.
- Tapping the badge opens a menu: **Update** / **Update Details** / **Ignore This Version**.
- **In-tweak download and install**: tapping Update downloads the IPA inside the tweak and then hands it to LiveContainer, which shows the “Install New / Overwrite” prompt. No browser redirect.
- **Embedded release notes**: update details show the Release notes or the update description provided by the source.
- **Ignore list**: ignore the current version of a specific app so it stops being reported; restore ignored versions with one tap.

### Triggers and Desktop Pet

- **Pet appearance** lets you choose the built-in pet, a custom image or a theme. Select **Download Themes** to browse the official Clawd catalog.
- **Dragging and docking** lets you leave the pet anywhere on screen. Near a side edge, it retracts after the configured delay. Tap to expand it, then tap again to open Settings.
- **State flashes**: app updates make the pet flash yellow; local IPA / local source updates or self-updates make it flash red.
- **Other triggers**: multi-finger tap (2 / 3 / 4 / 5 fingers), multi-finger long press, or shake, selectable in Settings.

### Notifications and Maintenance

- System update notifications and a test notification (notifications are delivered under LiveContainer).
- Automatic check interval, detection scope, and local detection switch.
- Source management: add extra sources, disable / enable sources.
- Diagnostics page: logs every check step, candidate filtering result, error, and rate-limit reason.
- **Self-update**: checks the latest GitHub Release of this repository against the current version; flashes red when an update is available, and the “Check Tweak Update” row in Settings shows release notes and auto-replaces the new `dylib`.

## Dependencies and Credits

<p align="center">
  <a href="https://github.com/LiveContainer/LiveContainer">
    <img src="https://avatars.githubusercontent.com/u/206676373?v=4" width="96" height="96" alt="LiveContainer">
  </a>
  <br>
  <sub>This tweak is injected into LiveContainer as a Tweak</sub>
</p>

| Project | Description |
| --- | --- |
| [LiveContainer](https://github.com/LiveContainer/LiveContainer) | **Required dependency**. LCUpdateChecker is injected into LiveContainer as a Tweak (`dylib`) and relies on its Tweak loading, installation prompts, and app list. It cannot run standalone outside LiveContainer. |
| [Getipa](https://github.com/sngxpro3/Getipa) | **Optional reference and credit**. Thanks to Getipa for inspiration around IPA sources and update management. Not a runtime dependency. |

## Installation

1. Before installing the tweak, open LiveContainer Settings, tap the version number 5 times to enable Developer Settings, then turn on the “Load Modules into LiveContainer” toggle（中文原名「向 LiveContainer 加载模块」）. The tweak relies on this toggle to load and will not take effect while it is off.
2. Open [Releases](https://github.com/githubdulong/LCUpdateChecker/releases/latest) and download the latest `LCUpdateChecker.dylib`.
3. Place `LCUpdateChecker.dylib` into LiveContainer's **Tweaks** folder (available under the LiveContainer directory in the Files app).
4. Go back to LiveContainer and **tap the tweak in the Tweaks list to sign it**.  
   **Important: the tweak is only loaded after signing. It will not take effect while unsigned.**
5. Fully quit and relaunch LiveContainer.
6. A desktop pet appears by default; tap it to open LCUpdateChecker Settings. You can switch to multi-finger gestures or shake in the “Trigger Method” setting.

> If your LiveContainer Tweaks list provides enable switches, make sure `LCUpdateChecker` is enabled as well.

## Upgrading and Uninstalling

### Upgrading

- **Manual upgrade**: download the new `LCUpdateChecker.dylib`, overwrite the old file in the Tweaks folder, return to LiveContainer, tap the tweak to sign it again, and restart LiveContainer.
- **In-tweak upgrade**: open LCUpdateChecker Settings → “Check Tweak Update” → “Download & Auto-Replace”. The tweak overwrites the old `dylib` in the Tweaks folder; then sign it in LiveContainer and restart LiveContainer to apply.

### Uninstalling

Delete `LCUpdateChecker.dylib` from LiveContainer's Tweaks folder and restart LiveContainer.

## Usage

### 1. Open Settings

The default trigger is the **desktop pet**; tap it to open Settings. Other trigger methods can be selected in Settings:

- Multi-finger tap (default 3 fingers; 2 / 4 / 5 selectable)
- Multi-finger long press
- Shake

### 2. Choose Detection Scope

| Scope | Behavior |
| --- | --- |
| Installed source URLs | Reads AltSources added in LiveContainer and matches versions by exact `bundleId` |
| Global GitHub | Searches GitHub repositories and filters candidates by name, iOS signals, and Release assets |
| Sources + GitHub | Uses both methods and cross-checks source versions with GitHub versions |

The “Local detection (IPA / local source)” switch is independent and enables local IPA and local source JSON checks.

“Built-in source aggregation” is enabled by default and adds SideStore Community, AltGallery, CyPwn, Quantum Source++, and WuXu, matching strictly by `bundleId`. Turn it off at the bottom of Settings if not needed.

### 3. Create and Enter a GitHub Token

Without a token, the anonymous quota is about 60 requests/hour. Supplying your own token raises the free quota to **5,000 requests/hour** (the GitHub Search API has a separate per-minute limit).

1. Sign in to GitHub, click your avatar → **Settings**.
2. Go to **Developer settings** at the bottom of the left sidebar → **Personal access tokens**.
3. Choose **Tokens (classic)** or **Fine-grained tokens** and generate a new token. No extra scopes are needed to read public repositories; copy the token after generating it.
4. Open LCUpdateChecker Settings → “GitHub Token”, paste the token, and save.
5. Tap “Validate Token / Quota” to confirm it works and see the remaining quota.

The token is stored only in the local Keychain and is used only for GitHub API requests.

### 4. Check and Review Results

- Tap “Check Now” to run a full check. The top row in Settings shows live progress (scanning apps, querying sources, searching GitHub, etc.).
- When finished, a summary shows updatable apps, pending candidates, elapsed time, errors, and rate-limit notes.
- A badge appears on LiveContainer app icons; the “Updates” section in Settings lists available updates and versions.
- Tap the badge menu:
  - **Update**: downloads the IPA inside the tweak and hands it to LiveContainer;
  - **Update Details**: shows current version → new version, source, and embedded release notes;
  - **Ignore This Version**: stops reporting this version of the app.

### 5. GitHub Candidates and Bindings

GitHub search can return apps with the same name. The tweak first performs an exact `bundleId` reverse lookup and extracts repository links from `Info.plist` / `LCAppInfo.plist`; candidates are ranked by confidence: high-confidence matches are auto-bound and checked in the same run, while low-confidence ones stay pending. The candidate list keeps only repositories that pass strict “name match + iOS signal + Release with an installable asset” filtering:

- Open Settings → “GitHub Bindings” and review candidates (repository name, stars, latest version, description). Tap the correct repository to bind it and re-check.
- **Bind Best Candidates for All**: binds the best strictly filtered candidate for every pending app.
- **Manual Binding**: choose an app and enter `owner/repo` or a GitHub repository URL.
- **Clear All Bindings and Re-match**: removes all bindings (including manual ones), clears candidate caches, and re-checks.
- Tap a binding to unbind it or open the repository on GitHub.
- If the local version and the candidate's latest version differ suspiciously, a ⚠️ warning appears; verify the source before binding.

### 6. In-Tweak Updates and LiveContainer Installation

After tapping Update in the badge menu or the detail page:

1. The tweak downloads the IPA in-app and shows progress; failures are retried automatically.
2. The downloaded file is handed to LiveContainer, which shows the “Install New / Overwrite Existing” prompt.
3. LiveContainer performs the installation; no browser is opened.

If the Release asset is not an IPA (for example zip / deb / tweak package), the tweak reports that it cannot install it directly and you need to handle it manually.

### 7. Self-Update

LCUpdateChecker checks the latest GitHub Release of `githubdulong/LCUpdateChecker`:

- When a newer version exists, the desktop pet flashes red.
- Settings → “Check Tweak Update” shows current version → latest version, release notes, a “Download & Auto-Replace” action, and a re-check button.
- After downloading, the old `LCUpdateChecker.dylib` in the Tweaks folder is overwritten automatically; sign it in LiveContainer and restart LiveContainer to apply.

### 8. Desktop Pet Parameters

In Settings → Pet Appearance → Download Themes, switch between two sources at the top: **Clawd Official** (the official catalog with previews, versions, sizes and licenses) and **Codex Pets** ([codex-pets.net](https://codex-pets.net), browsable by newest with paging and search). Select an entry to download it; you can cancel while it downloads. The plugin verifies the ZIP and extracts it into your chosen theme directory. Return to Pet Appearance to activate a compatible theme. Existing folders are preserved.

For manual installation, put each theme folder in LiveContainer’s `Documents/pets` with `theme.json` and `assets/` directly inside it. Reopen Pet Appearance to scan the directory. The player supports PNG, APNG, WebP and SVG themes. SVG playback supports common CSS keyframe animations and skips scripts. Docked pets reuse the regular idle animation when a mini idle asset is missing. Themes that explicitly disable mini mode stay expanded. Check the license for each theme before use.

Swipe left on a local theme in Pet Appearance and confirm to delete its entire folder. Deleting the active theme switches back to a built-in appearance.

Codex Pets packages contain `pet.json` and a `spritesheet.webp` grid (8 columns × 9 or 11 rows, 192×208 per cell). The plugin slices frames directly and maps rows to idle, running, alert, error and other states; downloaded pets land in the theme directory and can be selected like any theme.

- **Desktop pet size**: 24–120 slider (default 56)
- **Dockside opacity**: 10%–90% slider for opacity after docking (default 35%)
- **Dockside hide delay**: 0–60 seconds slider; 0 means never hide (default 3 s)
- Enable automatic peeking or adjust idle activity for themes that support docking.
- Flashes yellow for app updates, red for local updates or self-updates.

### 9. Notifications and Diagnostics

- Turning on “Update Notifications” requests system notification permission. If denied, enable it in iOS Settings → LiveContainer → Notifications. While the tweak is in the foreground, iOS does not show banners; notifications appear in Notification Center.
- “Test Notification” schedules a test notification 3 seconds later to confirm the notification channel works.
- “Diagnostics” shows the detailed steps of the latest check, candidate filtering, errors, and rate-limit reasons. Check it first when something goes wrong.

## Settings Reference

| Setting | Description |
| --- | --- |
| Enable Update Checking | Master switch |
| Trigger Method | Multi-finger tap / multi-finger long press / shake / desktop pet (default) |
| Finger Count | 2 / 3 (default) / 4 / 5 fingers |
| Check Interval | 1 / 3 / 6 / 12 / 24 hours or manual |
| Detection Scope | Installed source URLs / Global GitHub / Sources + GitHub |
| Local Detection (IPA / Local Source) | Enables local IPA and local source JSON checks |
| GitHub Token | Personal token stored in the local Keychain |
| Validate Token / Quota | Validates the token and queries remaining API quota |
| Source Management | Manages extra sources and disabled sources |
| GitHub Bindings | Confirm candidates, bind all, bind manually, clear wrong bindings |
| Ignore List | Review ignored versions and restore them |
| Badge Style | Red dot / new-version pill |
| Update Notifications | Send system notifications when updates are found |
| Test Notification | Schedules a test notification |
| Diagnostics | Shows the latest check log |
| Check Now | Runs a full check immediately |
| Pet Appearance | Built-in pet, custom image or theme |
| Download Themes | Browse the Clawd official catalog and Codex Pets (codex-pets.net) and install a ZIP |
| Storage | Choose theme and cache directories or clear downloaded cache files |
| Desktop Pet Size | 24–120 slider |
| Dockside Opacity | 10%–90% slider |
| Dockside Hide Delay | 0–60 second slider (0 = never hide) |
| Desktop Pet Help | Explains desktop pet interactions and parameters |
| Check Tweak Update | Checks for and downloads a new version of the tweak itself |
| Built-in Source Aggregation | Enabled by default; aggregates SideStore Community / AltGallery / CyPwn / Quantum Source++ / WuXu, can be disabled |

## FAQ

### The app crashes on launch / reports safe mode. What should I do?

The tweak has launch protection: if the previous initialization did not finish (crash, force quit, or abnormal exit), the next launch of LiveContainer automatically enters **safe mode**, skipping hooks and automatic checks while keeping basic gestures, to avoid repeated crashes.

1. Fully quit LiveContainer and launch it again; normal mode usually returns.
2. If the problem persists, check Settings → “Diagnostics” or `LCUC.log` in LiveContainer's Documents directory to see which hook / step failed.
3. If it still cannot recover, remove `LCUpdateChecker.dylib` from Tweaks, restart LiveContainer to confirm the system is normal, then put the tweak back and sign it again.

### It reports GitHub search limits / checks are slow. What should I do?

GitHub's repository search API has a **separate limit** (about 30 requests/minute), independent of the normal API quota. Anonymous access is also subject to the 60 requests/hour total limit. The tweak uses cached results when rate-limited and marks “Search quota / throttled cache” in Diagnostics.

- Add your own GitHub Token to raise the normal API quota to 5,000 requests/hour;
- Reduce check frequency and avoid tapping “Check Now” repeatedly;
- Prefer the “Installed source URLs” scope and enable Global GitHub only when needed;
- Wait a while and retry.

### What if an app with the same name is bound to the wrong repository?

Open Settings → “GitHub Bindings”:

1. Tap the wrong entry under “Bound” and choose “Unbind”;
2. Or use “Clear All Bindings and Re-match” (clears all bindings and candidate caches, then re-checks);
3. After re-checking, review each pending candidate's repository name, stars, and description, then tap the correct one;
4. If no candidate is correct, use “Manual Binding” and enter the right `owner/repo`;
5. If a candidate's latest version differs suspiciously from the local version, a ⚠️ warning appears; open the repository and verify before binding.

### How do I troubleshoot download failures?

- The tweak retries twice automatically. If it still fails, check whether the Release provides a `.ipa` / `.tipa` asset;
- Check that the network and proxy can reach `github.com` and `objects.githubusercontent.com`;
- Confirm the device has enough free storage;
- “Downloaded content is not a valid IPA” usually means the source URL is stale or returned a web page / error page; re-check or bind manually;
- Installation is handled by LiveContainer. If LiveContainer does not show the install prompt, check that LiveContainer is running normally and supports `livecontainer://install`.

### Updates or a red badge still show after overwriting with a new version. What should I do?

After installing a new version, the tweak validates the installed version and immediately clears stale update prompts and badges. If a brief stale item remains, restart LiveContainer or tap “Check Now”; if it still persists, check “Diagnostics” to see which local version was read.

### Why is the red badge / icon badge missing?

1. Confirm the “Updates” list in Settings actually contains an update; badges appear only when updates exist.
2. Check whether “Badge Style” is set to the new-version pill and whether the app is in the “Ignore List”.
3. Open “Diagnostics” and check for `banner class=NOT FOUND` or badge hook failures: badges rely on LiveContainer's `LCAppBannerRootView` layout hook, and the class name or hierarchy may change in a major LiveContainer update.
4. When badges fail, you can still update from the “Updates” list in Settings. Please report Diagnostics output in Issues so support can be added for the new LiveContainer version.

## Build

This repository includes a GitHub Actions workflow: pushing to `main` builds an unsigned `LCUpdateChecker.dylib` and uploads an artifact; pushing a `v*` tag creates a GitHub Release with the dylib attached.

Local build (requires the iOS SDK):

```bash
./build.sh
# You can point IOS_SDK at a specific SDK
IOS_SDK=/path/to/iPhoneOS.sdk ./build.sh
```

Frameworks: `UIKit`, `Foundation`, `Security`, `QuartzCore`, `CoreGraphics`, `UserNotifications`, `ImageIO`, `AVFoundation`, `CoreMedia`, and `compression`.

## Notes

- The delivered binary is an **unsigned** `dylib`. After installing it into LiveContainer, you must tap the tweak to sign it; otherwise it will not load.
- Persistent background checking is limited by iOS; checks run on launch, foreground return, scheduled wakeups, and manual triggers.
- Badges rely on LiveContainer's `LCAppBannerRootView` layout hook and reading `bundleId` via KVC. Major LiveContainer updates may affect badge positioning; the Updates list in Settings always remains available.
- Notifications follow LiveContainer's notification permission. While the tweak is in the foreground, iOS does not show banners; check Notification Center or the background.
- A self-update dylib downloaded by the tweak automatically replaces the old file in Tweaks; sign it again and restart LiveContainer to apply.
- Use trusted sources and GitHub repositories only. Global GitHub search may return repositories with the same name or unrelated repositories; verify before binding.

## Credits

- [LiveContainer](https://github.com/LiveContainer/LiveContainer): provides Tweak loading and app installation.
- [Getipa](https://github.com/sngxpro3/Getipa): reference project.
- Whale-chan animations come from [whale.clawdondesk.com](https://whale.clawdondesk.com/), by ZipZipPipe, 上善无形 and 鹿鹿, licensed CC BY-NC-SA 4.0; downloaded and cached on demand.
- Hash Sage animations come from [hash-sage-art.pages.dev/progress](https://hash-sage-art.pages.dev/progress/), by 鹿鹿; downloaded and cached on demand.
- Doraemon is a program-drawn non-commercial fan tribute; character © Fujiko F. Fujio / Fujiko Pro / Shogakukan; no official assets are bundled.
- All developers contributing to the LiveContainer ecosystem.

## License

[MIT](LICENSE)
