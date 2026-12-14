# Add-on support — Kodi PS4

**Updated:** 2026-12-03

## 1. Objective

The port must provide **full support for Kodi extensions**, not only boot
Kodi or run one test plugin:

- binary add-ons (PVR, inputstream, decoders, visualizations,
  screensavers);
- Python add-ons (`plugin.video.*`, `script.*`, `service.*`, metadata,
  subtitles) with embedded CPython and stdlib;
- repositories, install/update/remove, dependencies, services, settings,
  inputstreamhelper/Widevine and AddonBrowser;
- no add-on blocking because of missing memory: release caches, make the
  catalogue lazy and budget CPython.

`pvr.iptvsimple`, a 395-channel playlist, EPG, artwork or a repository
are **contract loads**, not packaged content. The PKG and runtime are
generic: no M3U/EPG, artwork, IP/MAC addresses, user paths or `userdata`.

## 2. Architecture

Kodi resolves and manages its add-ons. The port provides the host:

- Orbis ABI and C/C++ compatibility;
- generic module/PRX loader;
- add-on instance lifecycle and isolation;
- memory owners and quotas;
- threading, TLS and POSIX translation;
- Python runtime and `wchar_t` shims.

The ABI translation belongs in the build and runtime, never in an
add-on installer. Do not patch an add-on to make it load. If an add-on
fails, the bug is in the host: loader, ABI, memory, threads or POSIX
semantics.

## 3. Add-on types

- **Binary add-ons:** `ADDON_Create`, `GetTypeVersion`,
  `create_instance`, `destroy_instance`, `destroy`. Each module must
  receive its own interface and instance handle.
- **Python add-ons:** CPython 3.14.6, stdlib, services and plugins;
  bytecode (`.pyc`) caching is on by default (opt-out: `PS4_NO_PYC=1` or
  `/data/kodi-ps4/python-no-pyc`).
- **Repositories and dependencies:** install, update, remove and version
  checks must work through Kodi's own add-on manager.
- **DRM/inputstream:** treated as contract loads; no provider-specific
  logic in the port.

## 4. Validation

- Install and run representative add-ons for each family.
- Check `PS4OWNER` balances, `flex` and thread limits.
- Verify a clean shutdown with an add-on loaded.
- Test enable/disable and re-enable cycles without wedging Kodi.
- Test a failed instance: the host must clean up, not leak or crash.

Known gaps and current status are tracked in the public status document.
A temporary guard is diagnostic, never the final behaviour.

## 5. Package policy

- Runtime-only by default: no static PVR and no game cores.
- No playlists, EPG data, artwork, credentials, console addresses or
  user paths.
- User configuration lives in `userdata`.
- Add-ons are resolved by Kodi, not bundled per provider.

See [`PACKAGING-POLICY.md`](PACKAGING-POLICY.md) and
[`STATUS.md`](STATUS.md).
