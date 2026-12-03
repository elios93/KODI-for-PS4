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

port/diag/            DEVELOPMENT (not published)
  base.conf
  patches/            release series plus the current work-in-progress
  overlay/            diagnostic helpers and probes
  series
  MANIFEST
```

`port/` is the **release** series: platform and translator patches on the
RC2 base. Package `0.1.3` is built from `port/`. `port/diag/` is the
development-only diagnostic series; it is excluded from the public
snapshot and must not be used for a release package.

`addons/` currently contains `script.ps4.launcher` and
`pvr.iptvsimple`. `scripts/package-port.sh` copies them into the build tree
before packaging; they are not applied to the Kodi source tree.

> **Genericidad / Kodi en blanco.** `pvr.iptvsimple` es un add-on
> genérico que se enlaza built-in porque Orbis no ofrece `dlopen`; sus
> parches corrigen lifecycle y parseo, **no** un proveedor concreto. El
> PKG no contiene M3U/EPG, logos, IPs/MACs, rutas de usuario ni
> `userdata`; la configuración del usuario vive en `userdata`. Los 395
> canales/EPG son una **carga de contrato**, no contenido empaquetado.
> Cualquier parche de add-on debe ser genérico, documentado y reducido
> antes de publicar.

La traducción de ABI de los addons binarios se hace en la **build** y en
el **runtime de Kodi**, nunca en el instalador. Cada addon se compila una
vez con el toolchain de Orbis y entra por el registro built-in; el
instalador solo selecciona, verifica y registra el artefacto correcto.
Receta, auditoría de `wchar_t` y estado de `game.libretro`/FB Alpha:
`docs/PS4-BINARY-ADDONS.md`.

`port/addons/pvr.iptvsimple/` is a small patch series applied by
`scripts/build-pvr-iptvsimple.sh` on top of upstream commit `f917044`:

- `0001-fileutils-read-error.patch`: read-error handling and size cap.
- `0002-serialize-instance-startup.patch`: serializes PVR instance
  startup/reload across instances.
- `0003-gzip-bulk-append.patch`: one bulk append for the EPG gzip.
- `0004-bounded-parse-error.patch`: bounds `GetParseErrorString()` to
  a 4 KB window instead of copying the whole XMLTV on a parse error.
- `0005-epg-cache-integrity.patch`: strict gzip/xz (`Z_STREAM_END`/
  `LZMA_STREAM_END` + memlimit), read-error vs EOF, atomic `.tmp` +
  `RenameFile` cache per instance, `bad_alloc`/`status_out_of_memory`
  vs invalid XML, and the 5 s retry of a memory-deferred EPG load. It
  uses the optional `PS4MemoryLoadBudget/Limit` and `PS4BulkAlloc`
  symbols from the PS4 wrapper with a weak fallback.
- `0006-epg-string-caps.patch`: bounds `title`, `desc`, `sub-title`,
  `category` and credits to 256 KiB and reserves 4 KiB in the join, so a
  malformed/hostile XMLTV cannot grow a 6 MB `std::string` while flex is
  low. Normal EPG text is unchanged.
- `0007-pvr-direct-domain.patch`: marks `PlaylistLoader::LoadPlayList()`
  and `Epg::LoadEPG()` as direct-arena work on PS4.
- `0008-pvr-teardown-lock-order.patch`: stops/deletes the
  `ConnectionManager` before taking `IptvSimple::m_mutex`; avoids the
  teardown deadlock with `ConnectionEstablished()`.

`python/sitecustomize.py` is copied into the embedded stdlib during
packaging. It applies `TCP_NODELAY`, 1 MiB socket buffers and keepalive to
Python add-on sockets. It does not set hosts, IP addresses, SSIDs or MTU.

## Development and production packages

The console receives **two** packages for each round:

```text
dist/kodi-ps4-<base>-dev.pkg    port/diag  APP_VER=<base>d  full media/logs
dist/kodi-ps4-<base>-prod.pkg   port/      APP_VER=<base>   slim media
```

Build both with:

```bash
CONSOLE=<ip> ./scripts/package-variants.sh 0.1.2f --upload
```

The script applies each series with `--force`, builds and packages it, then
uploads both to `/user/data/pkg` and `/data/FPKGi/Downloads` with `-dev` and
`-prod` names. Use `--dev-only`/`--prod-only` to build one side, or
`--no-upload` to keep the packages local.

Rules:

- The **dev** package is the current WIP plus diagnostics; it is the one
  used to reproduce and instrument bugs on the console.
- The **prod** package is the release series with `SLIM_PKG=1` (CPython
  test/dev modules, desktop GL shaders and optional add-on payloads
  removed). It must not contain active traces or canaries.
- Capture the WIP into `port/diag` with:
  `PORT_DIR=port/diag ./scripts/kodi-port.sh capture`.
- Promote only the changes validated on the console from `port/diag` to
  `port/`; do not capture the dev tree over the release series.

Estado actual (2026-11-30): `0.1.2b` es el fallback estable. El PKG
`0.1.3` se construye desde `port/` (`APP_VER=0.1.3`, `SLIM_PKG=0`) y el
snapshot de código se etiqueta `v0.1.3-alpha1`; `port/diag/` contiene la
serie de diagnóstico y no se publica ni se usa para el PKG de release.

La validación de `0.1.2aj` cubrió el probe doble, `script.logviewer`,
Weather y PVR con `PYTHONDONTWRITEBYTECODE=1`. La causa raíz del
escritor `.pyc`/marshal de CPython sigue abierta; el workaround global
está en `PreparePS4Environment`.

## Normal workflow

1. Edit `src/kodi`.
2. Capture and check the changes:

   ```bash
   ./scripts/kodi-port.sh capture
   ./scripts/kodi-port.sh check
   ```

3. Build and package:

   ```bash
   ./scripts/package-port.sh <name>
   ```

`package-port.sh` calls `kodi-port.sh apply`. If the tree already matches
the capture it does nothing; if there are uncaptured changes it stops and
asks for `capture`.

## Commands

```bash
./scripts/kodi-port.sh status
./scripts/kodi-port.sh verify            # src/kodi matches the capture
./scripts/kodi-port.sh capture           # src/kodi -> port/
./scripts/kodi-port.sh check             # test the series in a clean worktree
./scripts/kodi-port.sh check --base REF  # test against another base
./scripts/kodi-port.sh apply [--force]   # rebuild src/kodi from port/
./scripts/kodi-port.sh update [REF]      # test/update the upstream base
```

`apply` does nothing when `src/kodi` already matches the capture (tracked in
`port/.applied`). `apply --force` always rebuilds and creates a backup:

- `build/port-backup-<date>.patch` (tracked changes)
- `build/port-backup-<date>-untracked.tar.gz` (new files)
- branch `port/backup-<date>`

`verify` is the check used by `package-port.sh`: uncaptured changes in
`src/kodi` stop packaging.

## Updating Kodi

```bash
./scripts/kodi-port.sh update origin/master
```

The command fetches the new base, tests the patch series on it and only
updates `base.conf` if everything applies. On conflicts it leaves the test
worktree and the exact command to finish:

```bash
./scripts/kodi-port.sh check --base origin/master --keep
# resolve conflicts in build/kodi-port-check.*
git -C build/kodi-port-check.* am --continue
./scripts/kodi-port.sh finalize build/kodi-port-check.* origin/master
```

`finalize` applies the WIP and overlay, updates `base.conf`, recaptures the
series, rebuilds `src/kodi` on the new base and runs `check`.

Do not use `git merge origin/master` inside `src/kodi` to update the base:
it mixes the port history with upstream and fills the tree with local
commits again.

## Rules

- Do not use `src/kodi` as permanent storage: capture changes.
- Do not edit `port/patches` by hand except to resolve a specific conflict;
  edit `src/kodi` and capture.
- New files go to `overlay/`; modifications to upstream files go to
  `patches/`.
- `check` must pass before packaging.
