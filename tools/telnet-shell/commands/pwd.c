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

#include <errno.h>
#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <unistd.h>

#include "sys.h"


int
main_pwd(int argc, char **argv) {
  /* The Orbis sandbox has no valid cwd (getcwd fails with EPERM), so the
   * shell tracks the directory itself in $PWD — see get_workdir(). */
  const char *pwd = getenv("PWD");

  printf("%s\n", (pwd && pwd[0]) ? pwd : "/");
  (void)argv;

  return EXIT_SUCCESS;
}


