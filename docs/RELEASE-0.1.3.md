# Kodi PS4 0.1.3 — release notes

**Status:** validated on console 2026-11-30 (15:30–15:34). The
code-only snapshot is published as `v0.1.3-alpha1`.
**Kodi base:** 22.0-RC2 Piers (`d686683a55d50e576dd282f53fb2bf9914931b38`).
**Package:** `kodi-ps4-0.1.3.pkg` (numeric release version; `APP_VER`
`0.1.3`).
**Source snapshot:** `v0.1.3-alpha1` (code-only GitHub release; no Kodi
source and no binary is uploaded there).
**Fallback:** `0.1.2b`.

## Highlights

- **Python add-ons are usable again.** Embedded CPython 3.14.6 is built
  with a 2-byte `wchar_t` ABI, while the Orbis libc linked by Kodi is
  patched for 4-byte `wchar_t`. The incomplete set of wide-character
  shims corrupted the heap and killed add-ons before their first line.
  `0.1.3` adds private 2-byte implementations for every wide/multibyte
  function CPython references (`wcscpy`, `wcscmp`, `wcsftime`,
  `mbstowcs`, `mbrtowc`, `wcrtomb`, `wcsrtombs`, …), renames those calls
  in the CPython build, and compiles the shim with `-fno-builtin` so the
  compiler cannot reintroduce 4-byte libc calls. The complete table and
  ABI rules are in `docs/PS4-WCHAR-ABI.md`.
- **Crash diagnostics now read the real PS4 register context.** The
  crash handler uses the FreeBSD `mcontext` layout (`mc[23]` for RIP,
  `mc[26]` for RSP), dumps `mc[0..31]` and scans the faulting stack.
  The previous `rip=0xf0` signature was a diagnostic artifact, not a
  real address.
- **Weather and PVR coverage was checked against the same ABI rule.**
  `pvr.iptvsimple` is built as a static add-on with no wide-character
  symbols, so it does not inject a 2-byte `wcs*` implementation into the
  4-byte Kodi executable. Weather and other Python add-ons use CPython
  and are covered by the shim table. Future binary add-ons must be
  audited with `nm -u` before release.
- Release packages build the release series only. The opt-in memory
  canary and allocation trace are compiled in but stay disabled unless
  their file/environment switch is set; no diagnostic output is produced
  by default. The full diagnostic series is development-only and is not
  part of the public snapshot.

## Source layout

The release contains **only this port's code**: the patch series,
overlay, GNM/GLES shim, platform translators, CPython shims, build
scripts and public documentation. Kodi is not vendored and is never
uploaded. Clone the official upstream at the commit in `port/base.conf`
and apply `port/` as described in `README.md`.

## Compatibility and privacy

- No telemetry, accounts, analytics or user identifiers.
- The package is generic: it contains no M3U/EPG lists, channel logos,
  provider URLs, credentials, console IP/MAC addresses or user paths.
- User configuration remains in the console `userdata` directory and is
  never copied to the repository or the package.
- See `PRIVACY.md` for the full data policy and `SECURITY.md` for
  vulnerability reporting.

## Validation build

`0.1.2ai` is the development package used to validate the CPython
changes before the production build:

- SHA-256 `93b6bb0041991c6270c653e3d5df48512b99b5d3fccd9582f868e6c30f455418`
- size `615,383,040` bytes
- `libpython3.14.a`: 25 `_Py_ps4_*` shims, zero unresolved
  `wcs*`/`wmem*`/`mb*` references
- `privacy: OK (core-stage)`

`0.1.2aj` is the validation package for the bytecode-cache workaround:

- SHA-256 `fcdb0a2d2334b78ef107adde46e643f426c439adc919ecf21616f6fccfc186fe`
- size `615,383,040` bytes
- adds `PYTHONDONTWRITEBYTECODE=1`
- `privacy: OK (core-stage)`

Package `0.1.3` is built from `port/` after the console checklist passes:

- SHA-256 `0fd3880a364b2c89db54b69e08ae47d22243e6cd5d2b31b698fabec94b4cd8c8`
- size `615,317,504` bytes
- `APP_VER`/`VERSION` `0.1.3`
- `pkg_validate` OK; `privacy: OK (core-stage)`

The source-only snapshot is `v0.1.3-alpha1`.

## Runtime note: bytecode cache

Package `0.1.3` starts the embedded interpreter with
`PYTHONDONTWRITEBYTECODE=1`. CPython's `.pyc` writer can corrupt the heap
on the Orbis allocator (`free`/`marshal`); disabling the cache avoids the
crash. Add-ons recompile from source when imported. The workaround was
validated with `0.1.2aj` (double probe, `script.logviewer`, Weather and
PVR); the root cause in the `.pyc`/marshal path is still under
investigation, so this is not the final fix.

## Known limitations

- 720p live streams can still end in `PS4 live … flushing` on some
  sources; the hardware decoder path is not yet considered final.
- Audio can hit `PORT_FULL` after repeated channel changes; the
  single-port redesign is still pending.
- The full add-on matrix (inputstream.adaptive, DRM/Widevine,
  visualizations, screensavers) is not yet part of the validation
  result.

These limitations are documented so users can choose the stable
fallback when they need the affected paths.

## Console validation (2026-11-30)

- [x] Install `kodi-ps4-0.1.3.pkg` and launch Kodi; GUI and Home menu
      work.
- [x] `script.ps4.probe` twice (`alpha1A`, `alpha1B`): both reach
      `get_content` and `window setText`; no crash.
- [x] `script.logviewer` twice: both reach `get_content` and
      `window setText`; no crash.
- [x] Weather: `MyWeather.xml` loads and the window responds.
- [x] PVR/IPTV: a large channel workload loads, `PVR Manager: Started`
      and `MyPVRGuide.xml` opens.
- [x] `crash.log` has no new entries after the 14:12:40 baseline;
      `JSONRPC.Ping` responds.
- [x] `pkg_validate` and `privacy-check.sh` pass.

## Package identity

Build the numeric package:

```bash
PORT_DIR="$PWD/port" VERSION=0.1.3 SFO_VERSION=0.1.3 \
  SLIM_PKG=0 ./scripts/package-port.sh 0.1.3
```

The source-only snapshot is prepared and tagged separately as
`v0.1.3-alpha1`.

The SHA-256 and byte size above are recorded in `CHANGELOG.md`. Do not
publish a package whose SHA-256 is not recorded there, and republish
only after the console checklist passes.

## License

Kodi is licensed under GPL-2.0-or-later. The port patches and scripts
are distributed under GPL-3.0. Third-party components keep their own
licenses; see `NOTICE.md`.
