/*
 * Generic 2-byte wchar_t shim for Orbis binary add-ons.
 *
 * The Orbis C ABI uses a 2-byte wchar_t, while Kodi's C++ and the patched
 * libc.a use 4 bytes (scripts/patch-libc-wchar.sh).  A C/C++ add-on that
 * really needs wide functions must not bind to the 4-byte libc symbols.
 *
 * This translation unit reuses the proven CPython shim implementation and
 * exposes it under the ps4wchar2_* prefix.  Link libps4wchar2.a and include
 * ps4_wchar2.h with PS4_WCHAR2_RENAME_STANDARD (or compile with the same
 * -D name mappings) to route wide calls here.
 */

#define _Py_ps4_wcslen ps4wchar2_wcslen
#define _Py_ps4_wmemcpy ps4wchar2_wmemcpy
#define _Py_ps4_wmemmove ps4wchar2_wmemmove
#define _Py_ps4_wmemset ps4wchar2_wmemset
#define _Py_ps4_wmemcmp ps4wchar2_wmemcmp
#define _Py_ps4_wmemchr ps4wchar2_wmemchr
#define _Py_ps4_wcscpy ps4wchar2_wcscpy
#define _Py_ps4_wcsncpy ps4wchar2_wcsncpy
#define _Py_ps4_wcscmp ps4wchar2_wcscmp
#define _Py_ps4_wcsncmp ps4wchar2_wcsncmp
#define _Py_ps4_wcschr ps4wchar2_wcschr
#define _Py_ps4_wcsrchr ps4wchar2_wcsrchr
#define _Py_ps4_wcstok ps4wchar2_wcstok
#define _Py_ps4_wcstol ps4wchar2_wcstol
#define _Py_ps4_wcscoll ps4wchar2_wcscoll
#define _Py_ps4_wcsxfrm ps4wchar2_wcsxfrm
#define _Py_ps4_wcsftime ps4wchar2_wcsftime
#define _Py_ps4_mbrtowc ps4wchar2_mbrtowc
#define _Py_ps4_mbsrtowcs ps4wchar2_mbsrtowcs
#define _Py_ps4_wcrtomb ps4wchar2_wcrtomb
#define _Py_ps4_wcsrtombs ps4wchar2_wcsrtombs
#define _Py_ps4_mbstowcs ps4wchar2_mbstowcs
#define _Py_ps4_wcstombs ps4wchar2_wcstombs
#define _Py_ps4_mbrlen ps4wchar2_mbrlen
#define _Py_ps4_mbsinit ps4wchar2_mbsinit

#include "../python-ps4/ps4_wchar.c"
