# KODI for PS4 — runtime environment

Code-only source snapshot for the PS4 port of **Kodi 22.0 RC2 Piers**.
The current line is **`0.1.4-alpha-1`** (binary `APP_VER` `0.1.4a1`).

This repository contains only the port: patch series, overlay, GLES/EGL
translator, platform glue, build scripts and public documentation. Kodi
itself is **not** vendored; clone the official upstream at the commit in
`port/base.conf` and apply `port/`.

The port follows a runtime-environment approach: Kodi keeps its own
logic, UI and add-on manager. The port supplies the Orbis ABI, loader,
memory/threading integration and translators. It does not patch
individual add-ons, games or providers.

## Build

Requirements: Linux host, OpenOrbis toolchain, `git`, `curl`, `tar`,
`clang`, `cmake`, `make`, `python3`, `pkg-config` and the host PCRE2
development files.

```bash
./build.sh --all
```

Use an existing toolchain with `PS4SDK`/`OO_PS4_TOOLCHAIN`. The PKG is
written to `dist/`; it is not part of this source snapshot.

## Layout

```text
port/base.conf   upstream Kodi commit
port/patches/    ordered patch series
port/overlay/    new files not covered by patches
port/addons/     non-Kodi files copied into the package
scripts/         build, packaging and console helpers
tools/gnm-engine GLES2/EGL shim on GNM
cmake/           PS4 toolchain files
```

## Validation

The runtime line has been exercised on a PS4: boot, memory owners,
thread stacks, log rotation and clean shutdown. The package is generic:
no playlists, EPG data, logos, credentials, console addresses or user
paths are shipped.

## Privacy

No telemetry, accounts or user identifiers. See [`PRIVACY.md`](PRIVACY.md).

## Documentation

- [`docs/STATUS.md`](docs/STATUS.md) — public status.
- [`docs/PHILOSOPHY-FODA.md`](docs/PHILOSOPHY-FODA.md) — runtime philosophy.
- [`docs/ADDONS-SUPPORT.md`](docs/ADDONS-SUPPORT.md) — add-on support.
- [`docs/PACKAGING-POLICY.md`](docs/PACKAGING-POLICY.md) — package policy.
- [`docs/RELEASE.md`](docs/RELEASE.md) — versioning and publication.
- [`docs/PS4-WCHAR-ABI.md`](docs/PS4-WCHAR-ABI.md) — `wchar_t` ABI.

## License

Kodi is GPL-2.0-or-later. This repository is distributed under GPL-3.0;
see `LICENSE` and `NOTICE.md`.
