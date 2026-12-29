# Smart Scaler Updater

See which versions of **NVIDIA DLSS**, **AMD FSR**, and **Intel XeSS** your games have installed. Update supported libraries in one pass, pin a version per game, or restore the game's original files.

SSU is a Linux desktop app built for **Bazzite and KDE**. It runs on demand and also includes a command-line scanner.

![SSU's Games tab showing installed upscaler versions, upgrade status, and per-game version controls](docs/screenshots/games.png)

*The Games tab, shown with fictional sample games.*

## What you can do

- **Find your games.** SSU reads install records from Steam, Heroic, Lutris, Bottles, and Faugus. Add a folder in **Settings** if a game is missing.
- **Get verified libraries.** SSU downloads eligible releases from NVIDIA, AMD, and Intel's SDK repositories and checks the vendor's signature before keeping a file.
- **Choose what each game uses.** Follow **Latest**, pin a specific release, or pick **Original**. Save a note and rating with a version to remember how it worked in that game.
- **Restore original files.** SSU saves a game's original upscaler files before replacing them. Restore one upscaler from its version selector or restore all games from **Settings**.

## Try it

The project is preparing its first alpha. You can [build and run SSU from source](#build-from-source) today.

1. Open **Games** and choose **Scan for games** from the arrow menu next to **Update All**.
2. Select a game to inspect its files, installed versions, and available choices. Selecting a version can apply it immediately.
3. When you're ready to make changes, **Update All** runs the tasks enabled in **Settings**. The default is to scan, download newer libraries, and upgrade eligible games.

![SSU's Settings tab showing the Update All tasks, extra game folders, and Restore all button](docs/screenshots/settings.png)

Close games before changing their files. The upgrade task checks Steam's running and updating state and skips newly detected anti-cheat titles by default. Keep protected games on **Original** when testing the alpha.

## Build from source

With Flatpak and Flathub configured, install the KDE SDK and build from the repo root.

```sh
flatpak install --user flathub org.kde.Sdk//6.11
./build.sh debug
```

Run the desktop app from the same directory.

```sh
flatpak run \
  --filesystem=home \
  --socket=wayland \
  --socket=fallback-x11 \
  --share=ipc \
  --share=network \
  --device=dri \
  --command=build-debug/src/app/ssu \
  org.kde.Sdk//6.11
```

For AddressSanitizer and UndefinedBehaviorSanitizer, run `./build.sh asan`. The automated tests use local fixtures. Vendor downloads in the app and CLI need network access.

## Development status

SSU uses C++23 and Qt 6 Widgets. The desktop app and `ssu-scan` share the same C++ core. Discovery, downloads, and per-game version controls have been verified for their current phases. The bulk upgrade workflow is implemented, with a manual anti-cheat re-check pending. Background updates, DLSS preset controls, and automatic discovery inside Windows launcher prefixes are still ahead.

- [Report an issue](https://github.com/danieltobey/Smart-Scaler-Updater/issues) with your distro, game, launcher, and relevant lines from the **Log** tab.
- [Change log](CHANGES.md) for what is implemented and verified.
- [Specs](docs/specs/README.md) and [design decisions](docs/decisions.md) for how SSU works.
