# Smart Scaler Updater (SSU)

SSU manages the upscaler libraries used by installed games: NVIDIA DLSS, AMD FSR, and Intel XeSS. It is a native Linux desktop app with a shared core library and a small command-line scanner.

## Current state

The main workflow is implemented: discover games from common launchers, identify their upscaler files, download vendor releases and verify them, keep each game's original files, and select or apply versions through safe file swaps. SSU also has an *Upgrade games* task with checks for running games, pending Steam updates, anti-cheat, and GPU support.

This is still an active development project and does not yet provide a packaged release. Specs 02–06 are verified for their current phases (spec 03 still needs a cold-disk timing measurement); spec 07 is built with one manual check pending; specs 08 and 09 are drafts. See the [spec index](docs/specs/README.md) and [change log](CHANGES.md) for details.

SSU is developed primarily for Bazzite and KDE. The application uses C++23, Qt 6 Widgets, and the KDE Flatpak SDK runtime.

## Build and test

Install the KDE SDK Flatpak runtime `org.kde.Sdk//6.11`, then run:

```sh
./build.sh debug
```

This builds SSU and runs its automated tests. For AddressSanitizer and UndefinedBehaviorSanitizer:

```sh
./build.sh asan
```

The test suite uses local fixtures; it does not access the network. SSU's library download features need network access when run in the application or CLI.

## Run the desktop app

From the repository directory after building:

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

For project structure, design decisions, and development rules, start with [`CLAUDE.md`](CLAUDE.md) and [`docs/decisions.md`](docs/decisions.md).
