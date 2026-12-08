/* Copyright (C) 2021 John Törnblom
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Orbis 10.01 blocks BSD accept()/fork()/pipe()/dup() inside the app
 * sandbox.  The server uses Sony's sceNet* API and runs each session in
 * the daemon process.
 */

#include <stdio.h>
#include <unistd.h>

#include <orbis/libkernel.h>

#include "netio.h"
#include "shell.h"
#include "sys.h"

int
main(void) {
  const int port = 2323;

  sys_notify("Serving telnet on port %d", port);
  sys_setprocname(TITLE_ID "(server)");
  sys_init();

  int listen_fd = net_listen(port);
  if(listen_fd < 0) {
    sys_notify("sceNet listen failed");
    return 1;
  }

  while(1) {
    int fd = net_accept(listen_fd);
    if(fd < 0) {
      sceKernelSleep(1);
      continue;
    }

    net_client(fd);
    shell_loop();
    net_close_client();
  }

  return 0;
}
