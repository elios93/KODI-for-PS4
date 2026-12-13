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
#include <unistd.h>
#include <stdlib.h>
#include <limits.h>

#include "sys.h"
#include "kern_orbis.h"


/**
 * Escape application sandbox and raise privileges.
 **/
int
main_jailbreak(int argc, char **argv) {
  char cwd[PATH_MAX];
  cwd[0] = '\0';

#ifdef __ORBIS__
  printf("jailbreak: sw_ver=0x%x\n", app_libc_sw_version());
  /* Do not continue on failure: sys_getcwd after a failed escape can
   * return NULL, and setenv with a NULL value would kill this
   * fork-less daemon.  Report and stay in the sandbox. */
  if(app_jailbreak() != 0) {
    printf("jailbreak: kexec failed errno=%d\n", errno);
    return EXIT_FAILURE;
  }
  printf("jailbreak: prison/rootvnode switched\n");
#endif

  if(getenv("PWD") != NULL) {
    setenv("OLDPWD", getenv("PWD"), 1);
  }
  /* After the rootvnode switch the inherited cwd sits outside the new
   * root and getcwd fails EPERM; restart from "/" in that case. */
  if(sys_getcwd(cwd, sizeof cwd) == NULL && chdir("/") == 0) {
    (void)sys_getcwd(cwd, sizeof cwd);
  }
  if(cwd[0] != '\0') {
    setenv("PWD", cwd, 1);
  } else {
    printf("jailbreak: getcwd failed errno=%d; PWD unchanged\n", errno);
  }

  /* setuid (not seteuid): on the console seteuid goes through setreuid
   * and fails EPERM even out of the jail, while setuid succeeds once
   * the prison is prison0.  setgid is ENOSYS on Orbis today; harmless. */
  if(setuid(0)) {
    perror("setuid");
  }
  if(setgid(0)) {
    perror("setgid");
  }

  return 0;
}
