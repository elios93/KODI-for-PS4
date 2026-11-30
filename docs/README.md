# Kodi PS4 documentation

- [`STATUS.md`](STATUS.md) — public status.
- [`RELEASE-0.1.3.md`](RELEASE-0.1.3.md) — release notes and validation.
- [`PUBLISHING-0.1.3.md`](PUBLISHING-0.1.3.md) — public-tree/privacy checklist.
- [`PS4-WCHAR-ABI.md`](PS4-WCHAR-ABI.md) — `wchar_t` ABI and shim table.

Kodi itself is not part of this snapshot. Clone the official upstream
into `src/kodi` before applying `port/`:

```bash
git clone https://github.com/xbmc/xbmc.git src/kodi
cd src/kodi && git checkout d686683a55d50e576dd282f53fb2bf9914931b38
```
