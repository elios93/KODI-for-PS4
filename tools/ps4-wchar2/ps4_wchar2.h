/*
 * ps4_wchar2.h - route wide-character calls to the 2-byte Orbis shim.
 *
 * Compile the add-on with -fshort-wchar and link libps4wchar2.a.  Then
 * either define PS4_WCHAR2_RENAME_STANDARD before including this header,
 * or use the ps4wchar2_* names directly.
 *
 * The header includes <wchar.h> first, so the declarations below get the
 * standard prototypes and the macros only affect the add-on's own calls.
 */

#pragma once

#include <wchar.h>

#ifdef __cplusplus
extern "C"
{
#endif

extern __typeof__(wcslen) ps4wchar2_wcslen;
extern __typeof__(wmemcpy) ps4wchar2_wmemcpy;
extern __typeof__(wmemmove) ps4wchar2_wmemmove;
extern __typeof__(wmemset) ps4wchar2_wmemset;
extern __typeof__(wmemcmp) ps4wchar2_wmemcmp;
extern __typeof__(wmemchr) ps4wchar2_wmemchr;
extern __typeof__(wcscpy) ps4wchar2_wcscpy;
extern __typeof__(wcsncpy) ps4wchar2_wcsncpy;
extern __typeof__(wcscmp) ps4wchar2_wcscmp;
extern __typeof__(wcsncmp) ps4wchar2_wcsncmp;
extern __typeof__(wcschr) ps4wchar2_wcschr;
extern __typeof__(wcsrchr) ps4wchar2_wcsrchr;
extern __typeof__(wcstok) ps4wchar2_wcstok;
extern __typeof__(wcstol) ps4wchar2_wcstol;
extern __typeof__(wcscoll) ps4wchar2_wcscoll;
extern __typeof__(wcsxfrm) ps4wchar2_wcsxfrm;
extern __typeof__(wcsftime) ps4wchar2_wcsftime;
extern __typeof__(mbrtowc) ps4wchar2_mbrtowc;
extern __typeof__(mbsrtowcs) ps4wchar2_mbsrtowcs;
extern __typeof__(wcrtomb) ps4wchar2_wcrtomb;
extern __typeof__(wcsrtombs) ps4wchar2_wcsrtombs;
/* Orbis' <wchar.h> omits these two legacy conversions. */
extern size_t ps4wchar2_mbstowcs(wchar_t *__restrict, const char *__restrict, size_t);
extern size_t ps4wchar2_wcstombs(char *__restrict, const wchar_t *__restrict, size_t);
extern __typeof__(mbrlen) ps4wchar2_mbrlen;
extern __typeof__(mbsinit) ps4wchar2_mbsinit;

#ifdef __cplusplus
}
#endif

#ifdef PS4_WCHAR2_RENAME_STANDARD
#define wcslen ps4wchar2_wcslen
#define wmemcpy ps4wchar2_wmemcpy
#define wmemmove ps4wchar2_wmemmove
#define wmemset ps4wchar2_wmemset
#define wmemcmp ps4wchar2_wmemcmp
#define wmemchr ps4wchar2_wmemchr
#define wcscpy ps4wchar2_wcscpy
#define wcsncpy ps4wchar2_wcsncpy
#define wcscmp ps4wchar2_wcscmp
#define wcsncmp ps4wchar2_wcsncmp
#define wcschr ps4wchar2_wcschr
#define wcsrchr ps4wchar2_wcsrchr
#define wcstok ps4wchar2_wcstok
#define wcstol ps4wchar2_wcstol
#define wcscoll ps4wchar2_wcscoll
#define wcsxfrm ps4wchar2_wcsxfrm
#define wcsftime ps4wchar2_wcsftime
#define mbrtowc ps4wchar2_mbrtowc
#define mbsrtowcs ps4wchar2_mbsrtowcs
#define wcrtomb ps4wchar2_wcrtomb
#define wcsrtombs ps4wchar2_wcsrtombs
#define mbstowcs ps4wchar2_mbstowcs
#define wcstombs ps4wchar2_wcstombs
#define mbrlen ps4wchar2_mbrlen
#define mbsinit ps4wchar2_mbsinit
#endif
