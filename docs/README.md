# Kodi PS4 documentation

- [`STATUS.md`](STATUS.md) — public status and packages.
- [`PHILOSOPHY-FODA.md`](PHILOSOPHY-FODA.md) — runtime philosophy and rules.
- [`ADDONS-SUPPORT.md`](ADDONS-SUPPORT.md) — add-on support objective.
- [`PACKAGING-POLICY.md`](PACKAGING-POLICY.md) — package contents and policy.
- [`RELEASE.md`](RELEASE.md) — versioning and publication process.
- [`PS4-WCHAR-ABI.md`](PS4-WCHAR-ABI.md) — `wchar_t` ABI and shim table.

Kodi itself is not part of this snapshot. Clone the official upstream
into `src/kodi` before applying `port/`:

```bash
git clone https://github.com/xbmc/xbmc.git src/kodi
cd src/kodi && git checkout d686683a55d50e576dd282f53fb2bf9914931b38
```
