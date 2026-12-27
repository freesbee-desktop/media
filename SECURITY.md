# Security

## Reporting a problem

Please do not report security problems in public issues or pull requests.
Write to **security@freesbee.dev** instead, with what you found, how to
reproduce it, and the Media version or commit. You will get an answer within
a week. Once a fix is out, the problem is described in the release notes, with
credit to you if you want it.

Freesbee is a one-person project for now: there is no bug bounty.

## Supported versions

Only the latest release, and the `main` branch, get security fixes.

## Threat model and boundaries

Downloaded video and audio files are untrusted input processed by native media
decoders (FFmpeg via `libmpv`; Qt Multimedia only in development builds off FreeBSD).
`freesbee-media` runs as an unprivileged user process and minimizes attack
surface around playback:

- **Local files only (no implicit network fetches):** `freesbee-media` rejects
  remote URL schemes (`http://`, `https://`, `rtsp://`, etc.) for media loading
  and disables `libmpv` Lua scripting, `ytdl`, and built-in terminal/OSC
  hooks (`load-scripts=no`, `ytdl=no`, `osc=no`, `terminal=no`).
- **Private playback state:** recent files and per-video resume positions are
  stored under `$XDG_STATE_HOME/freesbee-media/state.json` in a `0700`
  directory, written atomically via `QSaveFile` with `0600` permissions, and
  refuse symbolic links on both load and save.
- **Plain-text metadata and subtitles:** media tags, filenames, and external
  `.srt` subtitle captions are stripped of markup tags, control bytes, and
  bidirectional override characters, and rendered exclusively with
  `Text.PlainText`. External subtitle reads are capped at 4 MiB and skip
  symbolic links.
- **External links:** the About dialog opens links strictly over `https://`
  with a non-empty host, no embedded credentials, and no control characters.
- **Future hardening:** Capsicum sandboxing of decoder execution on FreeBSD
  is planned for a later release.
