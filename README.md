# KODI for PS4 — runtime environment

A source-only port of **Kodi 22.0 RC2 Piers** to the PlayStation 4,
built with the OpenOrbis toolchain and a small GLES2/EGL translator on
top of **sceGnm + sceVideoOut** (no Piglet/OpenGL).

The Kodi PS4 **runtime environment is official**. The published runtime
release is **`0.1.4a`** (binary `APP_VER` `0.1.4a`), tag `v0.1.4a`.
The latest validated local candidate is **`0.1.4cj`** (`APP_VER`
`0.1.4cj`), a development build that is **not published**. It carries
the runtime journal, the SQLite WAL/lock VFS fix, main-program symbol
resolution and the generic libretro core recipe, with DOOM running from
the add-on manager on console. This source snapshot is
**`0.1.6-alpha-1`** (`v0.1.6-alpha-1`); the planned binary label is
`0.1.6a1` (not built). Earlier `0.1.4b`–`0.1.4u` builds were test probes,
not releases.

This repository contains **only the port**: patch series, overlay,
translators, platform glue, build scripts and public documentation.
Kodi itself is not vendored. Clone the official upstream at the commit
in `port/base.conf` and apply `port/`; `src/kodi` is a disposable
working tree.

> The project is a runtime environment for Orbis that runs Kodi, not a
> port of one game or one add-on. Kodi keeps its logic, UI and add-on
> manager. The port supplies the ABI, loader, memory/threading
> integration and translators. It does not patch individual add-ons,
> games or providers.

## Contents

- [Status](#status)
- [Features](#features)
- [Requirements](#requirements)
- [Build from source](#build-from-source)
- [Installation](#installation)
- [Runtime and add-ons](#runtime-and-add-ons)
- [Validation and quality gates](#validation-and-quality-gates)
- [Privacy](#privacy)
- [Repository layout](#repository-layout)
- [Documentation](#documentation)
- [Contributing](#contributing)
- [License](#license)
- [FAQ](#faq)

## Status

| Item | Value |
|---|---|
| Published runtime | `0.1.4a` |
| Source release | `0.1.6-alpha-1` (tag `v0.1.6-alpha-1`) |
| Binary `APP_VER` candidate | `0.1.4cj` (not published) |
| Planned binary label | `0.1.6a1` (not built) |
| Kodi base | 22.0 RC2 Piers (`d686683a55d5`) |
| Runtime mode | runtime-only: no static PVR, no game cores |
| Build | `release-audit` PASS, `pkg_validate` PASS |
| Runtime code | `0.1.4cj` validated on console (2026-12-13) |

The runtime environment is official. `0.1.4a` is the published
runtime-only release. `0.1.4cj` is the latest validated local candidate,
**not published**: runtime-only, no static PVR and no game cores; it
adds the runtime journal, the SQLite WAL/lock VFS fix, main-program
symbol resolution and the generic libretro core recipe. The source
snapshot is `0.1.6-alpha-1`; the planned binary label `0.1.6a1` is not
built yet.
Nothing is published before console validation and the publication
decision. Binary packages are distributed separately; this repository
contains no PKGs, logs, sessions or console captures.

## Features

- **Kodi core** builds, links and starts through the GNM/GLES shim.
- **Estuary GUI** renders; text, menus, controller input and System Info
  work.
- **Video:** H.264 through Videodec2 on the video plane; SD/BT.601 and
  1080p share the YUV2RGB image path. Some sources still fall back to
  software or fail in `CreateDecoder`.
- **Audio:** stereo PCM through `sceAudioOut`, audio-master clock
  feedback and a rebuffer watchdog.
- **Network:** native `libSceHttp`/`libSceSsl` transport for FFmpeg
  HTTP(S); curl keeps OpenSSL for playlists, artwork, EPG and add-ons.
- **System Info:** real memory, CPU usage/frequency/temperature and
  storage.
- **Hardware profile:** model, firmware, language, date/time, time zone,
  HDMI mode, safe area, HDR10 capability and network are detected on
  first boot. Kodi applies the console time zone and locale.
- **Python:** embedded CPython 3.14.6 with the 2-byte `wchar_t` shim set;
  the runtime includes the one-time stdlib extraction and the Orbis
  `stat`/`O_CLOEXEC`/`mode_t`/ZIP/SQLite fixes.
- **PS4 apps:** `LaunchPS4App(titleId)` launches a title through
  `sceLncUtilLaunchApp`.

HDR is announced only when the display supports it, the swapchain is
10-bit and BT.2020/PQ metadata is present. Otherwise the output is
tone-mapped to SDR.

## Requirements

- Linux host. The OpenOrbis toolchain is Linux-only; use WSL2 or a Linux
  container on other systems.
- `git`, `curl`, `tar`, `clang`, `cmake`, `make`, `ar`, `python3`,
  `pkg-config`, `glslc` and the PCRE2 development files (`libpcre2-8`)
  used by the host SWIG build.
- OpenOrbis PS4 toolchain, or `PS4SDK`/`OO_PS4_TOOLCHAIN` pointing to an
  existing one.
- `PkgTool.Core` for packaging. `pkg_build` may need OpenSSL 1.1; point
  `LD_LIBRARY_PATH` at a compatible copy if your distribution does not
  provide it.

## Build from source

```bash
git clone https://github.com/washaka81/KODI-for-PS4.git
cd KODI-for-PS4

# One command: toolchain + Kodi + dependencies + port + build + PKG.
./build.sh --all
```

The first run downloads the toolchain and builds the target
dependencies, so it takes a while. Later runs are incremental.

The PKG is written to `dist/kodi-ps4-<version>.pkg` and its SHA-256 is
printed. The build runs the privacy check before packaging and never
includes `userdata`, playlists, EPG data, logs, databases or keys.

For a diagnostic build:

```bash
./build.sh --all --diag
```

The project is built from an official Kodi base plus `port/`; do not use
`src/kodi` as permanent storage for local changes. After editing it:

```bash
./scripts/kodi-port.sh capture
./scripts/kodi-port.sh check
```

## Installation

The PKG is installed on the PS4 with the Package Installer or FPKGi.
The package is generic: user configuration lives in `userdata`, never in
this repository or the PKG.

A typical flow:

1. Copy the PKG to the console package directory.
2. Install it from the Package Installer/FPKG.
3. Launch Kodi from the XMB.
4. Configure playlists, EPG, artwork and add-ons in Kodi.

The repository does not publish binaries, PKGs, console logs or
coredumps.

## Runtime and add-ons

Kodi resolves and manages its add-ons. The port provides the host:

- Orbis ABI and C/C++ compatibility;
- memory owners and quotas;
- threading, TLS and POSIX translation;
- Python runtime and `wchar_t` shims;
- module/PRX loading and add-on lifecycle (in progress).

The generic PRX/SPRX loader and the multi-instance add-on state machine
are the next runtime milestone. Until they are complete, binary add-ons
that require a dedicated loader may still depend on a specific path; the
goal is to load the modules Kodi resolves without per-add-on patches.

Binary and Python add-ons are contract loads. If an add-on fails, the
fix belongs in the host/runtime: loader, ABI, memory, threads or POSIX
semantics. The port does not patch individual add-ons or emulators.

`pvr.iptvsimple`, a large IPTV playlist, EPG, artwork or a repository
are validation loads, not packaged content. The runtime-only package
does not link a static PVR add-on; install PVR clients through Kodi's
add-on manager.

## Validation and quality gates

Before a build is considered ready:

- 0 compiler errors and 0 compiler warnings;
- `PkgTool.Core pkg_validate` passes;
- boot and runtime conformance pass on a PS4;
- `crash.log` has no new crash blocks;
- thread stacks, EAGAIN, memory quotas and arena counters are within
  budget;
- shutdown reaches `PS4RUNTIME stop` and `Exiting` without a hang,
  SIGSEGV or system coredump.

The current runtime code was validated on console as `0.1.3bd`. Its
shutdown uses `sceSystemServiceLoadExec("exit")` so PS4 does not reject
libc's `_exit` with SIGSYS and create a coredump.

Known limitations are tracked in [`docs/STATUS.md`](docs/STATUS.md); a
temporary guard is diagnostic, never the final behaviour.

## Privacy

No telemetry, accounts or user identifiers. The package and this
repository contain no:

- `userdata`, `addon_data`, playlists or EPG data;
- channel artwork, provider URLs or credentials;
- console IP/MAC addresses, user paths or captures;
- logs, databases, keys or coredumps.

See [`PRIVACY.md`](PRIVACY.md) and
[`docs/PACKAGING-POLICY.md`](docs/PACKAGING-POLICY.md).

## Repository layout

```text
port/base.conf   upstream Kodi commit
port/patches/    ordered patch series
port/overlay/    new files not covered by patches
port/addons/     non-Kodi files copied into the package
scripts/         build, packaging and console helpers
tools/gnm-engine GLES2/EGL translator on GNM
cmake/           PS4 toolchain files
docs/            public documentation
```

`src/` is not part of this repository. Clone the official upstream into
`src/kodi` before applying `port/`.

## Documentation

- [`docs/STATUS.md`](docs/STATUS.md) — public status and known limits.
- [`docs/PHILOSOPHY-FODA.md`](docs/PHILOSOPHY-FODA.md) — runtime
  philosophy, rules and scope.
- [`docs/ADDONS-SUPPORT.md`](docs/ADDONS-SUPPORT.md) — add-on support.
- [`docs/PACKAGING-POLICY.md`](docs/PACKAGING-POLICY.md) — package
  contents and policy.
- [`docs/RELEASE.md`](docs/RELEASE.md) — versioning and publication.
- [`docs/PS4-WCHAR-ABI.md`](docs/PS4-WCHAR-ABI.md) — `wchar_t` ABI.
- [`port/README.md`](port/README.md) — patch workflow.

## Contributing

See [`CONTRIBUTING.md`](CONTRIBUTING.md) and the issue/PR templates in
`.github/`. Keep changes generic: no provider-specific configuration, no
per-add-on patches and no console data in commits or releases.

## License

Kodi is licensed under GPL-2.0-or-later. This repository is distributed
under GPL-3.0; see [`LICENSE`](LICENSE) and [`NOTICE.md`](NOTICE.md).
Third-party components under `tools/` keep their own licenses.

## FAQ

### Why does the runtime use `0.1.4a`, `0.1.4b`, …?

`0.1.4a` is the published runtime-only release and the source tag is
`v0.1.4a`. `0.1.4b`–`0.1.4u` were diagnostic builds and are not
published as releases. `0.1.4cj` is the latest validated local
candidate and remains unpublished pending the second-add-on matrix and
the slim `0.1.6a1` package. The current source snapshot is
`0.1.6-alpha-1`, tagged `v0.1.6-alpha-1`.

### Where is the PKG?

Not in this repository. GitHub receives only the port code. The PKG is
distributed through the package channel and its SHA-256 is recorded in
[`CHANGELOG.md`](CHANGELOG.md).

### Does the port patch add-ons or emulators?

No. Kodi resolves its add-ons; the port provides the host. A failing
add-on is a host/runtime bug unless the add-on itself is broken.

### Does the package contain playlists, logos or EPG data?

No. Those are user configuration in `userdata`. The package is generic
and blank for any installation.

### Is HDR enabled?

Only with a compatible display, a 10-bit swapchain and BT.2020/PQ
metadata. Otherwise the image is tone-mapped to SDR.
