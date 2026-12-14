/* Copyright (C) 2021 John Törnblom

This program is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the
Free Software Foundation; either version 3, or (at your option) any
later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; see the file COPYING. If not, see
<http://www.gnu.org/licenses/>.  */

#pragma once

#include <stdint.h>
#include <stdlib.h>

#ifdef __ORBIS__
#include "../netio.h"
#endif

/* Raw __sysctl (syscall 202) bypassing the Orbis libc stub, which always
 * returns -1 without setting errno.  Returns 0 on success, -1 with errno
 * set on failure.  shell_sysctlbyname resolves dotted names through the
 * kernel's CTL_SYSCTL_NAME2OID node (no hard-coded MIB numbers). */
int shell_sysctl(const int *mib, unsigned int len, void *oldp, size_t *oldlenp,
                 const void *newp, size_t newlen);
int shell_sysctlbyname(const char *name, void *oldp, size_t *oldlenp,
                       const void *newp, size_t newlen);

char* get_workdir(void);
char* normpath(const char *path, char *buf, size_t bufsize);
char* abspath(const char *relpath);
void hexdump(void *data, size_t size);
