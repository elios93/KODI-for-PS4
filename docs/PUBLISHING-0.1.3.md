# Publishing 0.1.3 — privacy and release checklist

This checklist is part of the release process. It keeps the public
repository free of console data and user configuration.

**Kodi source is never uploaded.** The release contains only this
port's code, patches, build scripts and public documentation. Kodi is
fetched from the official upstream at the commit in `port/base.conf`.
`scripts/public-snapshot.sh` builds the public tree and removes `src/`
and `.gitmodules`; it fails if `src/` appears.

## 1. Public tree

Publish the source and the public documentation only:

- build and packaging sources: `CMakeLists.txt`, `cmake/`, `packaging/`,
  `ps4/`, `port/`, `scripts/`, `tools/`;
- public files: `README.md`, `CHANGELOG.md`, `VERSION`, `LICENSE`,
  `NOTICE.md`, `PRIVACY.md`, `SECURITY.md`;
- public documentation: `docs/PUBLIC-README.md` (becomes the public
  `README.md`), `docs/STATUS.md`, `docs/RELEASE-0.1.3.md`,
  `docs/PUBLISHING-0.1.3.md`, `docs/PS4-WCHAR-ABI.md`.

Development reference documents (`PS4-PYTHON.md`,
`PS4-NATIVE-HTTP.md`, `PS4-PVR-IPTV.md`, `ADDONS-SUPPORT.md`) stay in
the development tree; they contain internal links and are not part of
the public release snapshot.

Do **not** publish:

- `build/` and `dist/` (compiled artifacts, logs, packages);
- `src/kodi/` (regenerable upstream checkout);
- `docs/sessions/` (console evidence can contain private addresses and
  user paths);
- `userdata`, `addon_data`, M3U/EPG lists, logos, databases, coredumps,
  logs, keys, test captures and local toolchains;
- any file containing a console IP/MAC, provider URL, SSH key, token or
  user path.

## 2. Privacy checks

Before tagging or uploading:

```bash
./scripts/public-snapshot.sh build/public-0.1.3-alpha1
```

The script:

- copies only the port code and the curated English public docs;
- removes `src/`, `.gitmodules`, `build/`, `dist/`, `docs/sessions/`
  and the development-only `port/diag/` series;
- runs `privacy-check.sh` on the copied port/packaging;
- scans the public docs for console IP/MAC addresses and user paths;
- fails if `src/` appears in the snapshot.

The package staging area must also pass `privacy-check.sh` with no
`userdata`, `addon_data`, playlists, logs, databases or private
addresses.

## 3. Public wording

- Use English for release notes, status, changelog and package
  descriptions.
- Attribute the release to the project maintainers and contributors;
  public notes contain only project information.
- Do not include console serial numbers, IP/MAC addresses, provider
  URLs, account names, prompts or session identifiers.
- Keep historical development notes out of the public tree if they
  contain private evidence; summarize the result instead.

## 4. Release steps

1. Validate package `0.1.3` on the console using
   `docs/RELEASE-0.1.3.md`.
2. Record the final SHA-256 and byte size in `CHANGELOG.md`.
3. Run `./scripts/public-snapshot.sh build/public-0.1.3-alpha1`; confirm
   the snapshot has no `src/`, no `.gitmodules`, no `build/`, no `dist/`
   and no `docs/sessions/`.
4. Run the privacy checks above.
5. Tag the code-only snapshot `v0.1.3-alpha1` and publish it. The
   GitHub release contains **only this port's code**, never Kodi source
   and never a binary.
6. Distribute `kodi-ps4-0.1.3.pkg` (`APP_VER` `0.1.3`) through the
   package channel and record its SHA-256 in `CHANGELOG.md`; do not
   attach the PKG to the GitHub release.
7. Keep `0.1.2b` available as the stable fallback.

## 5. If something fails

Do not publish a package that has not passed console validation. If the
release candidate fails, keep the fallback and publish a new candidate
only after the fix is validated.
