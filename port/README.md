# PS4 port — patches outside the Kodi tree

`src/kodi` is a disposable working tree. The source of truth for the port
is this directory. The public release snapshot never contains `src/kodi`
or the Kodi source; it contains only the release series, its scripts and
public documentation. Clone the official upstream at the commit in
`base.conf` before applying the port.

```text
port/                 RELEASE
  base.conf           xbmc/xbmc commit the port applies to
  patches/            release patch series
  overlay/            new files that do not exist upstream
  addons/             add-ons packaged with the port
  python/             files for the embedded Python runtime
  series              release application order
  MANIFEST            release checksums

port/diag/            historical development snapshot (not published)
  base.conf
  patches/            old development series
  overlay/            diagnostic helpers and probes
  series
  MANIFEST
```

`port/` is the **single source series**: platform and translator patches
on the RC2 base. Both package variants are built from it;
`PS4_DIAG=ON` (development) keeps the probes/canaries and
`PS4_DIAG=OFF` (release) compiles them out. `port/diag/` is kept as
historical evidence and is not a build input. The public snapshot
contains only the release series, scripts and public documentation; it
never contains `src/kodi`.

`addons/` currently contains only `script.ps4.launcher`.
`scripts/package-port.sh` copies it into the build tree before packaging;
it is not applied to the Kodi source tree. The static `pvr.iptvsimple`
patch series and `scripts/build-pvr-iptvsimple.sh` were retired from the
release line; historical patches remain in Git history. The runtime
package does not link PVR: Kodi resolves PVR and other add-ons through the
loader/host.

## Generic runtime

PVR, Python, metadata, visualizations and games are **contract loads**,
not packaged content. The PKG contains no M3U/EPG lists, channel logos,
IP/MAC addresses, user paths or `userdata`; user configuration lives in
`userdata`. Do not patch an add-on to hide a host failure: fix the ABI,
the loader, the memory policy or the POSIX translation.

ABI translation for binary add-ons happens in the **build** and in the
**Kodi runtime**, never in the installer. Each add-on is compiled once
with the Orbis toolchain and enters through the host loader/registry.
The recipe, the `wchar_t` audit and the game-client status (legacy, not
packaged) are described in `docs/ADDONS-SUPPORT.md`.

`python/sitecustomize.py` is copied into the embedded stdlib during
packaging. It applies `TCP_NODELAY`, 1 MiB socket buffers and keepalive to
Python add-on sockets. It does not set hosts, IP addresses, SSIDs or MTU.

## Development and production packages

The console receives two packages for each round:

```text
dist/kodi-ps4-<base>-dev.pkg    port/  APP_VER=<base>d  PS4_DIAG=ON   full media/logs
dist/kodi-ps4-<base>-prod.pkg   port/  APP_VER=<base>   PS4_DIAG=OFF  slim media
```

Build both with:

```bash
CONSOLE=<ip> ./scripts/package-variants.sh <base> --upload
```

The script applies the series with `--force`, builds and packages each
variant, then uploads both to `/user/data/pkg` and
`/data/FPKGi/Downloads` with `-dev` and `-prod` names. Use
`--dev-only`/`--prod-only` to build one side, or `--no-upload` to keep
the packages local.

Rules:

- The **dev** package is `PS4_DIAG=ON`: the same runtime plus the probes,
  canaries and trace files used to reproduce and instrument bugs.
- The **prod** package is `PS4_DIAG=OFF`, `SLIM_PKG=1` (CPython test/dev
  modules, desktop GL shaders and optional add-on payloads removed) and
  must pass `release-audit.sh` in strict mode.
- Capture the current work into `port/` with
  `./scripts/kodi-port.sh capture`; validate it in the dev package first
  and promote the same patch to prod only after console validation.
- `port/diag/` is frozen historical evidence. Do not capture over it and
  do not use it for a build.

## Normal workflow

1. Edit `src/kodi`.
2. Capture the changes into `port/` and check that the series applies:

   ```bash
   ./scripts/kodi-port.sh capture
   ./scripts/kodi-port.sh check
   ```

3. Build and package the development variant.
4. Install it on the console, exercise the changed area and keep the
   logs.
5. Promote the same series to the production variant and run
   `release-audit.sh` in strict mode.
6. Publish only after the console validation and the privacy checks.

## Updating Kodi

```bash
./scripts/kodi-port.sh update origin/master
```

Resolve conflicts before touching `base.conf`. The base must remain an
official Kodi release; do not mix `master` by habit. The upstream overlap
report is written to `build/upstream-check.txt` by
`./scripts/check-upstream.sh`.

## Layout and license

The public snapshot contains the port, its build scripts and curated
public documentation. Kodi itself is not vendored. Third-party components
under `tools/` keep their own licenses; see `NOTICE.md` and `LICENSE`.
