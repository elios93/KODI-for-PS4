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

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>


#include "kern_orbis.h"
#include "_common.h"

int
main_sysctl(int argc, char **argv) {
  size_t size = 0;
  char *buf;

  if(argc <= 1) {
    fprintf(stderr, "%s: missing operand\n", argv[0]);
    return -1;
  }

#ifdef __ORBIS__
  if((shell_sysctlbyname(argv[1], 0, &size, 0, 0))) {
    perror(argv[0]);
  } else {
    buf = malloc(size);
    memset(buf, 0, size);

    if((shell_sysctlbyname(argv[1], buf, &size, 0, 0)) < 0) {
      perror(argv[0]);
    } else if (size > 0 && buf[size - 1] == '\0') {
      /* NUL-terminated printable values (kern.ostype and friends) read
       * better as text than as a hex dump. */
      int printable = 1;
      for(size_t i = 0; i + 1 < size; i++) {
        unsigned char c = (unsigned char)buf[i];
        if(c < 0x20 || c > 0x7e) { printable = 0; break; }
      }
      if(printable)
        printf("%s\n", buf);
      else
        hexdump(buf, size);
    } else {
      hexdump(buf, size);
    }
    free(buf);
  }
#endif

  return 0;
}

