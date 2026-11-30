# Changelog

All published packages for the Kodi PS4 port. The Kodi base is always an
official release; the current base is Kodi 22.0 RC2 Piers
(`d686683a55d50e576dd282f53fb2bf9914931b38`).

Package versions are numeric (`0.1.3`). The code-only GitHub snapshot is
tagged separately (`v0.1.3-alpha1`).

## 0.1.3 (2026-11-30)

**Validated on console.**

- Embedded CPython 3.14.6 uses a complete 2-byte `wchar_t` shim set,
  matching the interpreter's ABI without corrupting the 4-byte Kodi
  runtime. Python add-ons can reach their first line and complete.
- The embedded interpreter starts with `PYTHONDONTWRITEBYTECODE=1`.
  The CPython `.pyc` writer can corrupt the Orbis heap in the
  `marshal`/`free` path; disabling the cache avoids the crash while the
  root cause remains under investigation.
- The crash handler reads the FreeBSD `mcontext` (`mc[23]` for RIP,
  `mc[26]` for RSP), dumps the raw register array and scans the faulting
  stack. Previous reports with an implausible `rip` were a diagnostic
  artifact.
- UPnP interface discovery uses `sceNetCtl` when the Orbis
  `getifaddrs()` path is unavailable.
- The PVR EPG cache uses bounded gzip/xz decoding, atomic cache
  replacement and a conservative flexible-memory budget.
- Validation: Python probe twice, `script.logviewer` twice, Weather and
  PVR/IPTV (large channel workload, guide) completed without a new
  crash.
- Package: `kodi-ps4-0.1.3.pkg`,
  SHA-256 `0fd3880a364b2c89db54b69e08ae47d22243e6cd5d2b31b698fabec94b4cd8c8`,
  615,317,504 bytes.
- Fallback: `0.1.2b`.

## 0.1.2-alpha1 (2026-11-25)

**Validated on console.**

- The SD/BT.601 channel (854x480, H.264, SMPTE 170M) uses the base
  YUV2RGB image shader, the source YUV matrix and the 896-pixel packed
  FBO; the separate primaries-conversion program is disabled.
- A/V startup anchors the clock to the audio actually in flight, not to
  the theoretical ActiveAE maximum (`GENERAL_RESYNC` about -30 ms;
  initial error +23.6/-3.0 ms instead of +941.9 ms).
- Live playback uses audio-master clock feedback instead of changing the
  resample ratio; the periodic ±1 s oscillation is removed.
- Rebuffer recovery: if the presented video falls more than 2 s behind
  the clock, a watchdog flushes audio/video and re-runs the start sync
  (30 s cooldown).
- Calibration: 1080p/4K brightness, colour and contrast patterns; the
  image path measures within ±2 levels of the source.
- Native `libSceHttp`/`libSceSsl` transport for FFmpeg, Videodec2 hardware
  H.264 decode, PVR IPTV Simple, embedded CPython 3.14 and the packaged
  add-on launcher.
- Pending: exact linear BT.601→BT.709 primaries conversion, memory
  pressure under a large channel workload, 4K/HDR output and full add-on
  coverage.

## 0.1.1 (2026-11-14)

- First public PS4 port package: GLES2/EGL shim over GNM/VideoOut,
  audio and DualShock 4 input, network translators, PVR IPTV Simple,
  embedded Python and PKG packaging.
- Console bring-up, GUI rendering, local playback and the first network
  validation.

## 0.1.0 (2026-11-14)

- Initial repository and build tooling for the PS4 port.
