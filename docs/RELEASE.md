# Release process — Kodi PS4

**Updated:** 2026-12-03

The source version is stored in `VERSION` (for example
`0.1.4-alpha-1`). The PS4 `APP_VER`/`VERSION` in `param.sfo` is limited
to 7 characters, so a long source label uses a short binary label:

| Source release | Binary `APP_VER` | Tag |
|---|---|---|
| `0.1.4-alpha-1` | `0.1.4a1` | `v0.1.4-alpha-1` |

The GitHub release contains **only port code**. Never attach PKGs,
binaries, logs, databases, playlists, artwork, console captures or user
data.

## 1. Prepare

```bash
./build.sh --bump patch
# or edit VERSION and CHANGELOG.md
```

Keep the entry short and user-facing. Do not include console addresses,
user paths or provider URLs.

## 2. Build and test

```bash
./build.sh --all
```

The PKG is written to `dist/`. Require 0 errors and 0 warnings. Install
it on a PS4, exercise the changed area and keep the logs. Do not continue
if the package does not boot or if a new coredump appears.

## 3. Public snapshot

```bash
./scripts/public-snapshot.sh
```

The snapshot excludes `src/`, `build/`, `dist/`, `docs/sessions/`,
console logs, coredumps and local toolchains. It uses the English public
documentation and a privacy-reviewed link set.

## 4. Validate privacy

```bash
./scripts/privacy-check.sh
```

The public tree must contain no private IP/MAC addresses, user paths,
credentials, playlists, EPG data, logs or binaries. A single match blocks
the release.

## 5. Commit, tag and publish

```bash
git add VERSION CHANGELOG.md
git commit -m "release: v<version>"
./build.sh --tag
./build.sh --push --validated
```

`--validated` is the explicit confirmation that the PKG was tested on
console. Publish only code; distribute the PKG through the package
channel and record its SHA-256 in `CHANGELOG.md`.

See [`PACKAGING-POLICY.md`](PACKAGING-POLICY.md) and `PRIVACY.md`.
