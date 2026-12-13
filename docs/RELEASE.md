# Release process — Kodi PS4

**Updated:** 2026-12-13

The source version is stored in `VERSION`. `0.1.4a` is the published
runtime environment release; the PS4 `APP_VER`/`VERSION` in `param.sfo`
uses the same short label. `0.1.6-alpha-1` is the current source snapshot
(code only); the planned binary label is `0.1.6a1` (not built as a release
package). The latest validated local candidate is `0.1.4ch`, **not
published**. Publication of a binary release is pending the second-add-on
matrix and the slim release package.

| Source release | Binary `APP_VER` | Tag |
|---|---|---|
| `0.1.4a` | `0.1.4a` | `v0.1.4a` |
| `0.1.4ay` | `0.1.4ay` | none (validated candidate, not published) |
| `0.1.5-alpha-1` | `0.1.5a1` (planned) | `v0.1.5-alpha-1` (source snapshot) |
| `0.1.6-alpha-1` | `0.1.6a1` (planned) | `v0.1.6-alpha-1` (source snapshot) |

The GitHub release contains **only port code**. Never attach PKGs,
binaries, logs, databases, playlists, artwork, console captures or user
data.

## Version order

| Version | Role | Build |
|---|---|---|
| `0.1.4a` | Published runtime environment | 2026-12-03 |
| `0.1.4b`–`0.1.4u` | Diagnostic cuts | 2026-12-03 |
| `0.1.4v` | Validated local candidate, not published | 2026-12-04 |
| `0.1.4w` | Installed; runtime debt/PRX validated; not published | 2026-12-04 |
| `0.1.4ay` | Validated local candidate, not published | 2026-12-07 |
| `0.1.5-alpha-1` | Source snapshot; binary `0.1.5a1` planned | 2026-12-07 |
| `0.1.6-alpha-1` | Source snapshot; binary `0.1.6a1` planned | 2026-12-13 |

The version order is authoritative. `0.1.4-alpha-1` is a historical
pre-release; `0.1.4d1`/`d2` were invalid labels. The runtime package is
runtime-only: no static PVR, no game cores and no per-add-on patches.

## 1. Prepare

```bash
./build.sh --bump patch
# or edit VERSION and CHANGELOG.md
```

## 2. Build and test

Build the PKG, install it on the test console, exercise the changed area
and keep the logs. Do not continue if the PKG does not boot or if a new
coredump appears.

## 3. Commit and tag

Commit the version and changelog in the development tree, generate the
public snapshot, then commit it on the public branch. Create the
annotated tag `v<version>` on the public snapshot commit; do not tag the
development tree.

## 4. Publish to GitHub

The GitHub repository receives only the public code snapshot. Generate
it from the development tree:

```bash
./scripts/public-snapshot.sh /tmp/kodi-public
./scripts/privacy-check.sh /tmp/kodi-public/port /tmp/kodi-public/packaging
```

Commit the snapshot on a public release branch, create the annotated tag
`v<version>` on that commit and push the branch and tag. `main` is the
public snapshot branch; never push the development tree (with sessions,
logs or console notes) over it.

## 5. Privacy checklist

- `scripts/privacy-check.sh` passes.
- The PKG contains no `userdata`, add-on data, logs, databases, keys or
  private IP/MAC addresses.
- The release notes contain no personal data or console identifiers.
- No secrets or tokens are committed.
