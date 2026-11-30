# Kodi for PS4

A community port of **Kodi 22.0-RC2 Piers** to the PlayStation 4, built
with the OpenOrbis toolchain and a GLES2/EGL shim on top of
**sceGnm + sceVideoOut**. Kodi itself is not modified in behaviour; the
port supplies platform translators and a reproducible patch series.

**Status:** package `0.1.3` (`APP_VER` `0.1.3`), validated on console
2026-11-30. The code-only GitHub snapshot is `v0.1.3-alpha1`.
`0.1.2b` is the stable fallback.

## What is included

- `port/` — the patch series and overlay applied to a clean upstream
  Kodi checkout. Kodi source is **not vendored** in this repository.
- `tools/gnm-engine/` — the GLES/EGL shim, GNM helpers and shader
  pipeline.
- Platform translators for audio (`sceAudioOut`), native HTTP/TLS
  (`libSceHttp`/`libSceSsl`), storage and input.
- Embedded CPython 3.14.6 for Python add-ons, with a complete 2-byte
  `wchar_t` shim set for the Orbis ABI (`docs/PS4-WCHAR-ABI.md`).
- Build, packaging and console-validation scripts.

## Build from source

Kodi is an external dependency. Clone the official upstream at the
commit recorded in `port/base.conf`, then apply the port:

```bash
git clone https://github.com/xbmc/xbmc.git src/kodi
cd src/kodi
git checkout d686683a55d50e576dd282f53fb2bf9914931b38
cd ../..
./scripts/kodi-port.sh apply
VERSION=0.1.3 SFO_VERSION=0.1.3 ./scripts/package-port.sh 0.1.3
```

The resulting PKG is generic. It contains no user data, M3U/EPG lists,
logos or console configuration.

## Privacy

No telemetry, accounts or user identifiers. User configuration stays in
the console `userdata` directory and is never copied into the repository
or the package. See `PRIVACY.md` and `docs/PUBLISHING-0.1.3.md`.

## Known limitations

- 720p live streams can still end in `PS4 live … flushing` on some
  sources.
- Audio can hit `PORT_FULL` after repeated channel changes.
- The full binary add-on matrix (inputstream.adaptive, DRM/Widevine,
  visualizations) is not yet in the validation result.

## Documentation

- `docs/STATUS.md` — public status.
- `docs/RELEASE-0.1.3.md` — release notes and validation checklist.
- `docs/PS4-WCHAR-ABI.md` — `wchar_t` ABI and shim table.
- `CHANGELOG.md` — package history.
- `PRIVACY.md` — data policy.

## License

Kodi is licensed under GPL-2.0-or-later. The port patches and scripts
are distributed under GPL-3.0. Third-party components keep their own
licenses; see `NOTICE.md`.
