# Changelog

## Unreleased

- Build: built as C++20 (C++17 before), the standard Freesbee and its apps
  follow.

## 0.45.0

- New: first public release of Media (`freesbee-media`), a video and audio
  player for local files:
  - **Video & compact audio playback:** plays local video and audio files using `libmpv` (native OSS audio on FreeBSD), with the file's tags and format in the audio view.
  - **Folder stepping & resume:** navigate previous/next files in the same folder (`[` / `]`), keep recent files, and automatically remember per-video playback position (`0700`/`0600` atomic state storage).
  - **Subtitles & audio tracks:** auto-discovers matching `.srt` / `.vtt` files in the same folder, supports switching subtitle and audio tracks, speed (`0.5×–2×`), repeat, fullscreen (`F`), and a Wayland idle inhibitor that keeps the screens on while video is playing.
  - **Offline demo & localization:** includes `--demo`, `--demo-audio`, and `--demo-empty` modes, Brazilian Portuguese (`pt_BR`) translations, integrated `F1` Help documentation, and core/security unit tests.
