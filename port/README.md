# PS4 port — patches outside the Kodi tree

The port is kept as a patch series and an overlay, applied to a clean
checkout of the official Kodi source. The public repository does not
vendor Kodi.

```text
port/
  base.conf    upstream Kodi commit the port applies to
  patches/     release patch series
  overlay/     files that do not exist upstream
  addons/      add-ons packaged with the port
  python/      files for the embedded Python runtime
  series       application order
  MANIFEST     checksums
```

## Apply the port

Clone Kodi at the commit recorded in `base.conf`, then apply the series:

```bash
git clone https://github.com/xbmc/xbmc.git src/kodi
git -C src/kodi checkout "$(sed -n 's/^KODI_BASE=//p' port/base.conf)"
./scripts/kodi-port.sh apply
```

`src/kodi` is a disposable working tree. The source of truth for the port
is `port/`; edits made directly in `src/kodi` are captured back into the
series with `./scripts/kodi-port.sh capture`.

## Packaging

`scripts/package-port.sh` applies the release series, builds Kodi and the
GLES/EGL shim, and writes the PKG to `dist/`. The package is generic: it
contains no user data, playlists, EPG data, logos, credentials or
console-specific configuration.

## Add-ons

`pvr.iptvsimple` is built as a static add-on and linked into the
executable because the Orbis `dlopen()` is a stub. Its local patches live
in `port/addons/pvr.iptvsimple/` and are applied by
`scripts/build-pvr-iptvsimple.sh`.

`script.ps4.launcher` is copied into the package as a normal Python
add-on. User configuration remains in the console `userdata` directory.
