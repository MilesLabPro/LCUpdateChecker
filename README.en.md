# LCUpdateChecker

Update checker for apps installed in LiveContainer (AltSource / GitHub / local sources, in-plugin updates, desktop pet).

![LCUpdateChecker](assets/icon.png)

## Features

- **Update detection**: scans apps installed in LiveContainer and matches AltStore/SideStore sources by original bundleId; optionally searches GitHub (strict filtering: name match + iOS signals + installable release assets, candidates confirmed one by one), or checks local IPA / local source JSON files.
- **Badge**: apps with updates get an iOS-style red badge (or version pill); tap it for Update / Details / Ignore this version.
- **In-plugin updates**: downloads inside the plugin and hands off to LiveContainer to install (new / overwrite prompt), no browser detour.
- **Self-update check**: checks for new plugin releases, shows release notes, one-tap download and replace; re-sign and restart to apply.
- **Settings**: check interval (manual / 1–24h), scope (sources / GitHub / both), source management, ignore list, GitHub token stored in Keychain with quota display.
- **Notifications**: system notification when updates are found (manual checks included), with a test-notification button.
- **Desktop pet**: default trigger — tap the pet to open settings. Built-in program-drawn Doraemon; downloadable Codex Pets / Whale-chan / Hash Sage animations (browse all, download only what you pick, native animation playback, no cache limit), or a custom image. Sliders for size, docked opacity, dock delay and peek interval (leftmost = never peek); smooth dragging, edge snap, docked fade; yellow blink for updates, red for local updates. Shows on the LC home screen and in other apps, never duplicated.
- **Triggers**: desktop pet (default) / multi-finger tap / multi-finger long-press / shake; settings show only the selected mode's options.
- **Diagnostics**: scan, bindings, cache and recent errors on one page.

## Install

1. Download `LCUpdateChecker.dylib` from Releases (single unsigned dylib).
2. Put it in LiveContainer's Tweaks folder, sign and enable it in LC (or inject into LC itself).
3. Restart LiveContainer and tap the desktop pet to open settings.

## Build

- Local: `./build.sh` (iOS SDK required)
- GitHub Actions: push to main builds an artifact; `v*` tags publish a Release (single unsigned dylib)

## Notes

- Requires LiveContainer; no background checks (LC registers no BGTask identifier) — launch / foreground / manual only.
- Plugin files live under `Documents/LCUpdateChecker/`; theme downloads can use a custom folder.

## Credits

- Whale-chan animations from [whale.clawdondesk.com](https://whale.clawdondesk.com) by ZipZipPipe, 上善无形 and 鹿鹿, CC BY-NC-SA 4.0.
- Hash Sage animations from [hash-sage-art.pages.dev/progress](https://hash-sage-art.pages.dev/progress) by 鹿鹿.
- Codex Pets from the [codex-pets.net](https://codex-pets.net) community, downloaded on demand.
- Doraemon is a program-drawn non-commercial fan tribute; character © Fujiko F. Fujio / Fujiko Productions / Shogakukan. No official assets bundled.
