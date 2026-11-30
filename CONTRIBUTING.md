# Contributing

Thanks for helping with the Kodi PS4 port.

## Ground rules

- Kodi stays Kodi. The port adds platform translators (GLES/EGL→GNM,
  FFmpeg/network/TLS/DNS/audio) and the minimum glue needed to build
  against the Orbis toolchain. Changes to Kodi logic, UI or behavior need
  a maintainer-approved exception in the issue or pull request.
- Keep the port generic. Do not add channel lists, EPG URLs, logos,
  credentials, console IP/MAC addresses or user-specific paths.
- Test on a PS4 before proposing a release change. A change that has not
  run on hardware is a draft, not a release.

## Workflow

1. Read `README.md`, `port/README.md`, `PRIVACY.md` and, for the Python
   ABI, `docs/PS4-WCHAR-ABI.md`.
2. Clone the official Kodi source at the commit in `port/base.conf` and
   apply the port:
   ```bash
   ./scripts/kodi-port.sh apply
   ```
3. Edit `src/kodi` (a disposable working tree), then capture the change:
   ```bash
   ./scripts/kodi-port.sh capture
   ./scripts/kodi-port.sh check
   ```
4. Run the upstream check before building and review its report locally:
   ```bash
   ./scripts/check-upstream.sh
   ```
   Do not commit the report or any `build/` output.
5. Build and package:
   ```bash
   VERSION=0.1.3 SFO_VERSION=0.1.3 ./scripts/package-port.sh 0.1.3
   ```
6. Install the PKG on a PS4, exercise the changed path and keep the logs
   locally. Do not attach unsanitized logs to a public issue.

## Privacy and repository hygiene

Never commit or attach:

- names, email addresses, account names or other personal data;
- console or home-network IP/MAC addresses, SSIDs, hostnames or user paths;
- `userdata`, `addon_data`, databases, playlists, EPG data, logos or
  credentials;
- logs, screenshots or videos that were not sanitized;
- tokens, keys, certificates or `.env` files.

Use placeholders such as `<console>`, `<host>`, `<server>` and
`<user-data>`.

## Pull requests

Include a short summary, the reason for the change, the PS4 test result
and any known limitations. Keep patches focused; do not mix unrelated
translator, packaging and documentation changes. Do not attach PKGs,
coredumps or private logs.
