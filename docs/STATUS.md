# Kodi PS4 — public status

**Updated:** 2026-11-30
**Kodi base:** 22.0-RC2 Piers (`d686683a55d50e576dd282f53fb2bf9914931b38`)
**Release candidate:** package `0.1.3` (`APP_VER` `0.1.3`), validated on
console 2026-11-30. **Source snapshot:** `v0.1.3-alpha1` (ready to
publish; code only).
**Stable fallback:** `0.1.2b`

## What works

- Kodi core builds, links and starts on PS4 through the GNM/GLES shim.
- Estuary GUI renders; text, menus, controller input and System Info work.
- H.264 video through Videodec2 on the video plane; 1080p and SD/BT.601
  paths are the validated ones.
- Stereo PCM audio through `sceAudioOut` with audio-master clock feedback.
- Native `libSceHttp`/`libSceSsl` transport for FFmpeg HTTP(S); curl keeps
  OpenSSL for M3U, logos, EPG and add-ons.
- `pvr.iptvsimple` 22.6.5 for M3U/HLS/TS and EPG.
- Embedded CPython 3.14.6 for Python add-ons; the 2-byte `wchar_t` shim
  set is fixed in package `0.1.3` (see `PS4-WCHAR-ABI.md`).
- PS4 applications can be launched from Kodi through `LaunchPS4App`.

## 0.1.3 focus

Package `0.1.3` is the release candidate for the CPython 2-byte
`wchar_t` ABI fix and the bytecode-cache workaround; the code-only
GitHub snapshot is `v0.1.3-alpha1`. Previous development builds
(`0.1.2af`–`0.1.2ah`) are diagnostic and must not be used as releases.
The final package SHA-256 and validation result are recorded in
`CHANGELOG.md`.

## Runtime note

The embedded interpreter starts with `PYTHONDONTWRITEBYTECODE=1`.
CPython's `.pyc` writer can corrupt the heap on the Orbis allocator
(`free`/`marshal`); disabling the cache avoids the crash. Add-ons
recompile from source when imported. The root cause is still under
investigation.

## Known limitations

- 720p live streams can still end in `PS4 live … flushing` on some
  sources.
- Audio can hit `PORT_FULL` after repeated channel changes.
- The full binary add-on matrix (`inputstream.adaptive`, DRM/Widevine,
  visualizations, screensavers) is not yet in the validation result.

## Source layout

This repository contains only the port: patch series, overlay, shim,
translators, CPython shims, scripts and public documentation. Kodi
source is not vendored or uploaded; clone the official upstream at the
commit in `port/base.conf` and apply `port/`.

## Privacy

No telemetry, accounts or user identifiers. The package is generic and
does not include user data, M3U/EPG lists, logos, provider URLs,
credentials, console IP/MAC addresses or user paths. See `PRIVACY.md`.

## Documentation

- `RELEASE-0.1.3.md` — release notes and validation checklist.
- `CHANGELOG.md` — package history.
- `PS4-WCHAR-ABI.md` — 2-byte/4-byte `wchar_t` map and shim table.
