# Kodi PS4 — public status

**Updated:** 2026-12-13
**Kodi base:** 22.0-RC2 Piers (`d686683a55d50e576dd282f53fb2bf9914931b38`)
**Published runtime environment:** `0.1.4a` (`APP_VER` `0.1.4a`, runtime-only).
**Source release:** `v0.1.6-alpha-1` (tag, code only).
**Latest validated local candidate:** `0.1.4cj` (diag, installed), validated on console 2026-12-13 (clean boots, ctypes callbacks, IAGL, Cave Story/Gghost launch+stop cycles, repository add-on install, SQLite WAL with add-on databases, runtime journal, DOOM from IAGL); **not published**. Previous validated candidate: `0.1.4ci` (TMDbHelper startup crash closed), before it `0.1.4ch`.
**Planned binary label:** `0.1.6a1` (not built as a release package).
**Working version (`VERSION`):** `0.1.6-alpha-1`.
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
- Embedded CPython 3.14.6 with the 2-byte `wchar_t` shim set. The
  `0.1.4ay` candidate includes the one-time stdlib extraction and the
  Orbis `stat`/`O_CLOEXEC`/`mode_t`/ZIP/SQLite fixes; `0.1.4a` remains
  the published baseline.
- PS4 applications can be launched through `LaunchPS4App(titleId)`.

The runtime follows Kodi's own add-on manager. PVR, Python and binary
add-ons are contract loads; the port does not patch individual add-ons.
The package never ships playlists, EPG data, artwork, credentials, console
addresses or user paths.

## Runtime line

`0.1.4a` is the published runtime-only release. `0.1.4ay` is the latest
validated local candidate, **not published**: runtime-only, no static
PVR, no game cores and no per-add-on patch. It adds:

- the upstream busy-dialog backport that releases the graphics context
  and frame-move guard while waiting for the player, fixing the playback
  stop/start deadlock;
- the active-Home guard in the pre-playback memory release, so returning
  from video keeps the Home menu, its textures and the controller focus;
- a native `libSceHttp` connection pool for FFmpeg HLS (clean-EOF reuse,
  15 s wall-clock TTL, one fresh retry including a failed first read;
  patch 021; `0.1.4bb` diag is built and pending console validation,
  `0.1.4ay` remains installed);
- the SELF/ELF module inspector, `sysconf` translation, the add-on shim
  with a single host heap, and the Python `stat`/ZIP/SQLite/`sendfile`
  fixes.

Console validation of `0.1.4ay` covered repeated playback start/stop,
Stop/Select/Stop, Home/focus/Back, runtime conformance boot PASS and a
0-byte `crash.log`. The second-add-on matrix, `inputstream.adaptive`/
Widevine, visualizations/screensavers and the slim `0.1.5a1` package are
still pending. Binary packages are distributed through the package
channel, not this repository.

## Known limitations

- 720p live streams can still end in a flushing state on some sources.
- Audio can hit `PORT_FULL` after repeated channel changes.
- The full binary add-on matrix (`inputstream.adaptive`, DRM/Widevine,
  visualizations, screensavers) is not yet validated.
- Game add-ons remain blocked: the available cores are not Orbis
  SELF/PRX artifacts and the runtime does not link a game client.
- HDR is announced only with a compatible display, a 10-bit swapchain
  and BT.2020/PQ metadata; otherwise the output is tone-mapped to SDR.
- `0.1.4ay` is a development candidate; publication is pending the
  second-add-on matrix and the slim `0.1.5a1` release package.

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
