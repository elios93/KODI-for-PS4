# Packaging policy — Kodi PS4

**Updated:** 2026-12-03

## 1. One active package and one fallback

- Keep one tested runtime package and, at most, one fallback.
- The binary package is distributed separately from this code-only
  repository.
- Regenerate `SHA256SUMS` after every cleanup.
- Do not accumulate intermediate builds.

## 2. Runtime-only by default

- `SLIM_PKG=1` forces `SKIP_GAME_BUILD=1`: FBNeo/FB Alpha are not built.
- `SKIP_PVR_BUILD=1` avoids linking `pvr.iptvsimple`; Kodi resolves it.
- `PS4_BUILTIN_PVR=OFF` and `PS4_BUILTIN_GAME=OFF` are the runtime
  defaults. PVR and games are contract loads, not packaged content.
- The host loads the add-ons Kodi resolves; it does not patch individual
  add-ons or emulators.

## 3. Blank package

The PKG contains no:

- M3U/EPG lists, channel artwork or `userdata`;
- IP/MAC addresses, user paths or console-specific memory sizes;
- provider assets or per-load overrides.

User configuration lives in `userdata`, never in `port/` or the PKG.
Memory/performance settings must be optional, documented and generic by
default.

## 4. Release verification

1. Run the upstream check and review its report.
2. Build with `./scripts/package-port.sh <version>`; require 0 errors and
   0 warnings.
3. Run `PkgTool.Core pkg_validate` on the PKG.
4. Install and test on a PS4: boot, `crash.log`, clean shutdown and log
   rotation.
5. Record SHA-256, size, console path and result in `CHANGELOG`, the
   status document and the session log.

No build is published without a console test. If it cannot be tested, it
remains a local candidate, not a release.
