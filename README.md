# Media

Video and audio player for local files on the [Freesbee](https://github.com/freesbee-desktop/freesbee) desktop.

![Media screenshot](docs/screenshots/media.png)

## Features

- **Unified video and audio player:** open files from Files (`video/*` and `audio/*`), drag and drop onto the window, or reopen from **Recent Files**.
- **Compact audio window:** audio files switch automatically to a compact layout with the file's tags (title, artist, album), its format, and transport controls.
- **Folder navigation & resume:** step through sibling media files in the same folder (`[` / `]`) without playlists, and automatically resume videos where you left off.
- **Subtitles & audio tracks:** auto-loads companion `<same-name>.srt` / `.vtt` files, with one-click track switching for subtitles and audio streams.
- **Playback controls:** seek bar, speed (`0.5×–2×`), repeat, volume/mute, fullscreen (`F`), and the screens stay on while a video plays (a Wayland idle inhibitor, which labwc honors).
- **Desktop integration:** built on `Freesbee.UI`, follows light and dark themes, ships with `pt_BR` translations, and opens integrated `F1` Help documentation.

## Building

### FreeBSD 15 (`libmpv` with native OSS audio)

```sh
pkg install cmake ninja git pkgconf mpv qt6-base qt6-declarative qt6-tools qt6-wayland
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

To build against local checkouts of Freesbee and Mahina:

```sh
cmake -B build -G Ninja \
  -DFETCHCONTENT_SOURCE_DIR_FREESBEE=/path/to/freesbee \
  -DFETCHCONTENT_SOURCE_DIR_MAHINA=/path/to/mahina
cmake --build build
```

On FreeBSD, `libmpv` and Qt Wayland are required. Elsewhere, for development only, CMake falls back to `Qt6::Multimedia` when `libmpv` is not installed.

## Usage

```sh
./build/freesbee-media                       # Welcome screen & recent files
./build/freesbee-media /path/to/video.mkv    # Open a video directly
./build/freesbee-media --demo --dark         # Sample video playback view
./build/freesbee-media --demo-audio --dark   # Sample compact audio player view
./build/freesbee-media --demo-empty --dark   # Sample welcome & recent files view
```

## Shortcuts

- `Space` — Play / Pause
- `Left` / `Right` — Seek -5 s / +5 s (`Shift` for ±30 s)
- `Up` / `Down` — Volume +5% / -5%
- `M` — Mute / Unmute
- `F` — Full Screen (`Esc` to exit)
- `[` / `]` — Previous / Next file in folder
- `Ctrl+O` — Open file
- `F1` — Open Help
- `Ctrl+Q` — Quit

## Changelog

See [CHANGELOG.md](CHANGELOG.md).

## Security

> [!IMPORTANT]
> Please do not report security problems in public issues: email
> security@freesbee.dev instead. See [SECURITY.md](SECURITY.md).

## License

BSD-2-Clause. See [LICENSE](LICENSE).

The `freesbee-media` binary links libmpv (GPLv2+), so the program as
distributed is covered by the GPL as a whole; the code in this
repository stays BSD-2-Clause.
