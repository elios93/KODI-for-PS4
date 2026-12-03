# PS4 `wchar_t` ABI — 2-byte shims

**Port rule:** Kodi's C++ and the linked libc use **4-byte** `wchar_t`.
CPython, Python add-ons and binary add-ons built with the Orbis SDK use
**2-byte** `wchar_t`. The Kodi↔add-on boundary is UTF-8 (`char*`); a
`wchar_t*` is never passed across it. All wide conversions stay inside
their own module.

## 1. ABI map

| Component | `sizeof(wchar_t)` | Built by | Status |
|---|---|---|---|
| Kodi C++ / libc++ | 4 | port clang++ | stable; do not change |
| `libc.a` / `libc.prx` in the PKG | 4 | `scripts/patch-libc-wchar.sh` | patched for Kodi C++ |
| CPython 3.14.6 | 2 | `scripts/build-python-ps4.sh` (`-fshort-wchar`) | private `_Py_ps4_*` shims |
| Python add-ons (`weather.multi`, `script.*`, `plugin.video.*`, `service.*`) | 2 | embedded CPython | covered by the CPython shims |
| Binary Orbis add-ons (`pvr.iptvsimple`, future `inputstream.*`, decoders) | 2 | SDK/OpenOrbis | UTF-8 add-on API; `libps4wchar2.a` if wide calls are present |
| Add-on de juego sin funciones anchas | 2 (C ABI) | Orbis SDK | 0 wide references; no shim |
| Add-on de juego con `wcs*` | 2 (C ABI) | Orbis SDK | `wcslen`/`wcsrtombs`/`wcstombs` → `libps4wchar2.a` |
| Kodi ↔ add-on C API | — | `char*` UTF-8 | no `wchar_t` crossing |

`pvr.iptvsimple` was audited: its static library contains **no**
`wcs*`/`wmem*`/`mb*` symbols (neither defined nor undefined), so the
static link does not inject a 2-byte implementation into the 4-byte Kodi
executable. Its `.so` contains wide definitions from its own 2-byte
libc; in the PS4 package Kodi uses the static library. If a future
add-on is loaded with `dlopen`, use `RTLD_LOCAL` so its `wcs*` symbols
do not interpose Kodi's 4-byte functions.

Weather and the other Python add-ons run inside CPython and are covered
by the table below.

## 2. Complete 2-byte shim set

Implemented in `tools/python-ps4/ps4_wchar.c` and renamed in
`scripts/build-python-ps4.sh` with `-Dname=_Py_ps4_name`. Every shim uses
2-byte `wchar_t` and UTF-8 at the `char*` boundary.

| Function | Shim | Used for |
|---|---|---|
| `wcslen` | `_Py_ps4_wcslen` | `getpath`, `fileutils`, `sys.path` |
| `wmemcpy` | `_Py_ps4_wmemcpy` | wide buffer copies |
| `wmemmove` | `_Py_ps4_wmemmove` | overlapping copies |
| `wmemset` | `_Py_ps4_wmemset` | initialization |
| `wmemcmp` | `_Py_ps4_wmemcmp` | comparison |
| `wmemchr` | `_Py_ps4_wmemchr` | search |
| `wcscpy` | `_Py_ps4_wcscpy` | path/format copies |
| `wcsncpy` | `_Py_ps4_wcsncpy` | bounded copies |
| `wcscmp` | `_Py_ps4_wcscmp` | comparison |
| `wcsncmp` | `_Py_ps4_wcsncmp` | bounded comparison |
| `wcschr` | `_Py_ps4_wcschr` | search |
| `wcsrchr` | `_Py_ps4_wcsrchr` | reverse search |
| `wcstok` | `_Py_ps4_wcstok` | tokenization |
| `wcstol` | `_Py_ps4_wcstol` | numeric parsing |
| `wcscoll` | `_Py_ps4_wcscoll` | collation |
| `wcsxfrm` | `_Py_ps4_wcsxfrm` | collation transform |
| `wcsftime` | `_Py_ps4_wcsftime` | `time.strftime` |
| `mbstowcs` | `_Py_ps4_mbstowcs` | locale → wide |
| `mbrtowc` | `_Py_ps4_mbrtowc` | UTF-8 → wide |
| `mbsrtowcs` | `_Py_ps4_mbsrtowcs` | UTF-8 string → wide |
| `wcstombs` | `_Py_ps4_wcstombs` | wide → locale |
| `wcrtomb` | `_Py_ps4_wcrtomb` | wide → UTF-8 |
| `wcsrtombs` | `_Py_ps4_wcsrtombs` | wide string → UTF-8 |
| `mbrlen` | `_Py_ps4_mbrlen` | sequence length |
| `mbsinit` | `_Py_ps4_mbsinit` | state (stateless) |

`mbstowcs`/`mbrtowc` decode UTF-8 into a 2-byte `wchar_t`. Code points
outside the BMP are replaced with U+FFFD because a single 2-byte
`wchar_t` cannot represent a full surrogate pair; add-on paths are BMP
in practice. `wcsftime` converts the wide format to UTF-8, calls
`strftime`, and converts the result back to 2 bytes.

### 2.1 Generic binary-add-on library

The same implementations are available outside CPython:

```bash
./scripts/build-ps4-wchar2.sh
# installs $KODI_DEPS/lib/libps4wchar2.a and
#          $KODI_DEPS/include/ps4-wchar2/ps4_wchar2.h
```

A C/C++ add-on that uses wide functions must be compiled with
`-fshort-wchar`, link `libps4wchar2.a`, and include `ps4_wchar2.h`
with `PS4_WCHAR2_RENAME_STANDARD` (or call the `ps4wchar2_*` names
directly). The build script checks that `wcslen` maps to
`ps4wchar2_wcslen` and never to the 4-byte libc symbol.

This is only for add-ons that actually use wide calls. The UTF-8
`char*` add-on API does not cross the `wchar_t` boundary:
`pvr.iptvsimple` and the game add-ons without wide calls contain
**zero** `wchar_t`, `wcs*`, `wmem*` or `mb*` references. Their blocker
is `dlopen`, not the wide ABI; they must be linked as built-in add-ons.

A game add-on whose audio path references `wcslen`, `wcsrtombs` and
`wcstombs` is the exception. It is compiled with `-fshort-wchar`,
includes `ps4_wchar2.h`, and its undefined wide references are renamed
to `ps4wchar2_*`; Kodi links `libps4wchar2.a`.

The shim belongs to the **build** and the **Kodi runtime**, never to the
add-on installer.

`PYTHONUTF8=1` remains necessary so `Py_DecodeLocale` takes
`_Py_DecodeUTF8Ex`, but it is **not** a substitute for the shims.

## 3. Debugging with GDB

The local `gdb` MCP (gdb-mcp) is the dynamic complement to REA/Kuna for
C/asm work. It debugs the PS4 ELF or an exported core on the host; it
does **not** attach to the console on this setup:

- `gdb_create_session` / `gdb_load_core` for `build/kodi-core.elf` or a
  coredump; `gdb_backtrace`, `gdb_registers`, `gdb_read_memory`,
  `gdb_disassemble_around_pc`.
- Set breakpoints on `_Py_ps4_wcscpy`, `_Py_ps4_mbstowcs` or
  `_Py_ps4_wcsftime` to verify the 2-byte buffers; the target DWARF
  reports `sizeof(wchar_t) == 2`.
- The PS4 port `3232` is the klog/TTY stream, **not** a GDB stub. Do not
  use `target remote`/`gdb_attach` against it. A live attach needs a
  real stub (and `ptrace_scope=0` for local processes).
- For a console crash, the handler's `mc[23]`/`mc[26]`, `mc[0..31]` and
  `uc-scan` are the first evidence. Use `nm`/`objdump` for symbolization;
  `addr2line` can be stale for this ELF (it once reported `texture.c` for
  an address that was actually `malloc`).
- If a coredump is exported, load it with `gdb_load_core` or REA
  `inspect_recorded_crash`; otherwise the PS4-side handler is the only
  reliable source.

The detailed gdb-mcp setup (profiles, ptrace limits, safe mode) is in the
development `GDB-MCP.md`; it is not part of the public release snapshot.

## 4. Rules

1. Do **not** add `-fno-short-wchar` to CPython: it would break the ABI
   of Orbis binary add-ons.
2. Do **not** pass `wchar_t*` through the add-on API; use `char*` UTF-8.
3. Every new binary add-on (`inputstream.adaptive`, visualizations,
   decoders) must be audited with `nm -u | grep -E 'wcs|wmem|mb'`.
   If it uses wide functions, build it with 2-byte shims or convert at
   the boundary.
4. Kodi C++ must not call `PyUnicode_FromWideChar`/
   `PyUnicode_AsWideChar` with `std::wstring`; `PythonInvoker.cpp`
   already converts to UTF-8 (`PyUnicode_FromStringAndSize`).
5. Rebuild `libpython3.14.a` and Kodi after any change to
   `ps4_wchar.c` or `WCHAR_RENAMES`; replacing only the PKG is not
   enough.

## 5. Status

- `libpython3.14.a` was rebuilt with the complete table: 25 `_Py_ps4_*`
  symbols and **zero** unresolved wide references (`wcs*`/`wmem*`/`mb*`).
  The shim is compiled with `-fno-builtin`; the rest of CPython with
  `-fno-builtin-wcslen`, so the compiler cannot reintroduce 4-byte
  libc calls.
- `0.1.2ai` is the development validation build. Package `0.1.3` is the
  release candidate built from `port/` after the console checklist
  passes; its source-only snapshot is `v0.1.3-alpha1`.
- `0.1.2ah` (`PYTHONUTF8=1` only) was installed and still crashed in
  `malloc`; it is not a release candidate.
