# Kodi PS4 — public status

**Updated:** 2026-12-03
**Kodi base:** 22.0-RC2 Piers (`d686683a55d50e576dd282f53fb2bf9914931b38`)
**Official runtime environment:** `0.1.4a` (`APP_VER` `0.1.4a`, runtime-only).
**Source release:** `v0.1.4a` (tag, code only).
**Latest validated binary:** package `0.1.4a` (`APP_VER` `0.1.4a`), validated on console 2026-12-03.
**Previous validated binary:** package `0.1.3` (`APP_VER` `0.1.3`), validated 2026-11-30.
**Runtime code:** console-validated as `0.1.3bd`.
**Diagnostics:** `0.1.4b` / `0.1.4c` (test probes, not releases).
**Version order:** `0.1.4a` (official) → `0.1.4b`/`0.1.4c` (diagnostics) → `0.1.4d` (planned). Dates do not override the version order.
**Fallbacks:** `0.1.3ay` (runtime), `0.1.3b` (vanilla release).

## What works

- Kodi core builds, links and starts on PS4 through the GNM/GLES shim.
- Estuary renders; text, menus, controller input and System Info work.
- H.264 video through Videodec2 on the video plane; SD/BT.601 and 1080p
  share the YUV2RGB image path.
- Stereo PCM audio through `sceAudioOut`, with audio-master clock
  feedback and a rebuffer watchdog.
- Native `libSceHttp`/`libSceSsl` transport for FFmpeg HTTP(S); curl
  keeps OpenSSL for playlists, artwork, EPG and add-ons.
- System Info reads memory, CPU usage/frequency/temperature and storage.
- First boot builds a generic hardware/TV profile (model, firmware,
  language, date/time, time zone, HDMI mode, safe area, HDR10 capability
  and network). Kodi applies the console time zone and locale.
- Embedded CPython 3.14.6 with the 2-byte `wchar_t` shim set.
- PS4 applications can be launched through `LaunchPS4App(titleId)`.

The runtime follows Kodi's own add-on manager. PVR, Python and game
add-ons are contract loads; the port does not patch individual add-ons or
emulators. The package never ships playlists, EPG data, artwork,
credentials, console addresses or user paths.

## Runtime line

`0.1.4a` is the first official runtime-only release line: no static PVR
add-on, no FBNeo/FB Alpha, no per-add-on patch. The build has **0 errors
and 0 warnings**; the `0.1.4a` binary is validated on console 2026-12-03
(boot PASS, clean Quit, `crash.log` 0 B, no coredump/SIGSYS). The same
runtime code was validated on console:

- boot and runtime conformance pass;
- owner accounting and quotas are present;
- thread stacks are 512 KiB/1 MiB with no EAGAIN;
- startup rotates `crash.log`/`thread.log`;
- shutdown reaches `PS4RUNTIME stop` and `Exiting` without a coredump or
  SIGSYS, using `sceSystemServiceLoadExec("exit")`.

The 10-cycle PVR soak is an add-on/legacy test and still fails at the 4th
enable; it is not the runtime baseline. Binary packages are distributed
through the package channel, not this repository.

## Known limitations

- 720p live streams can still end in a flushing state on some sources.
- Audio can hit `PORT_FULL` after repeated channel changes.
- The full binary add-on matrix (`inputstream.adaptive`, DRM/Widevine,
  visualizations, screensavers) is not yet validated.
- Generic PRX/SPRX loading and the multi-instance add-on lifecycle are
  still in progress.
- HDR is announced only with a compatible display, a 10-bit swapchain
  and BT.2020/PQ metadata; otherwise the output is tone-mapped to SDR.

## Source layout

This repository contains only the port: patch series, overlay, shim,
translators, CPython glue, scripts and public documentation. Kodi source
is not vendored; clone the official upstream at the commit in
`port/base.conf` and apply `port/`.

## Privacy

No telemetry, accounts or user identifiers. The package is generic and
contains no user data, playlists, EPG data, artwork, provider URLs,
credentials, console IP/MAC addresses or user paths. See `PRIVACY.md`.

## Documentation

- [`README.md`](README.md) — documentation index.
- [`RELEASE.md`](RELEASE.md) — versioning and publication.
- [`PACKAGING-POLICY.md`](PACKAGING-POLICY.md) — package contents.
- [`ADDONS-SUPPORT.md`](ADDONS-SUPPORT.md) — add-on support.
- [`PHILOSOPHY-FODA.md`](PHILOSOPHY-FODA.md) — runtime philosophy.
- [`PS4-WCHAR-ABI.md`](PS4-WCHAR-ABI.md) — `wchar_t` ABI.
