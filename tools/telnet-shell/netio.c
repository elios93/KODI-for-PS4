/* Copyright (C) 2021 John Törnblom
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * sceNet-backed console I/O.  Orbis rejects BSD bind/listen/accept inside
 * the app sandbox, but the official sceNet* API works in a user app.
 */

#include "netio.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <orbis/Net.h>
#include <orbis/Sysmodule.h>
#include <orbis/libkernel.h>

static OrbisNetId g_client = -1;
static OrbisNetId g_listen = -1;

int
net_listen(unsigned short port) {
  if((int32_t)sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET) < 0)
    return -1;

  if(sceNetInit() < 0)
    return -1;

  if(sceNetPoolCreate("telnet-shell", 4 * 1024 * 1024, 0) < 0)
    return -1;

  OrbisNetId fd = sceNetSocket("telnet-shell", ORBIS_NET_AF_INET,
                               ORBIS_NET_SOCK_STREAM, 0);
  if(fd < 0)
    return -1;

  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(port);

  if(sceNetBind(fd, (OrbisNetSockaddr *)&addr, sizeof(addr)) < 0) {
    sceNetSocketClose(fd);
    return -1;
  }
  if(sceNetListen(fd, 5) < 0) {
    sceNetSocketClose(fd);
    return -1;
  }

  g_listen = fd;
  return fd;
}

int
net_accept(int listen_fd) {
  OrbisNetId fd = sceNetAccept(listen_fd, NULL, NULL);
  if(fd < 0)
    return -1;
  g_client = fd;
  return fd;
}

void
net_client(int fd) {
  g_client = fd;
}

void
net_close_client(void) {
  if(g_client >= 0)
    sceNetSocketClose(g_client);
  g_client = -1;
}

ssize_t
net_read(int fd, void *buf, size_t len) {
  (void)fd;
  if(g_client < 0)
    return -1;
  int32_t rc = sceNetRecv(g_client, buf, len, 0);
  if(rc <= 0)
    return 0;
  return rc;
}

ssize_t
net_write(int fd, const void *buf, size_t len) {
  (void)fd;
  if(g_client < 0 || len == 0)
    return 0;
  const char *p = buf;
  size_t done = 0;
  while(done < len) {
    int32_t rc = sceNetSend(g_client, p + done, len - done, 0);
    if(rc <= 0)
      return done ? (ssize_t)done : -1;
    done += (size_t)rc;
  }
  return (ssize_t)done;
}

static int
net_vprintf(const char *fmt, va_list ap) {
  char buf[4096];
  int n = vsnprintf(buf, sizeof(buf), fmt, ap);
  if(n < 0)
    return n;
  if((size_t)n >= sizeof(buf))
    n = (int)sizeof(buf) - 1;
  net_write(0, buf, (size_t)n);
  return n;
}

int
net_printf(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int n = net_vprintf(fmt, ap);
  va_end(ap);
  return n;
}

int
net_fprintf(FILE *stream, const char *fmt, ...) {
  (void)stream;
  va_list ap;
  va_start(ap, fmt);
  int n = net_vprintf(fmt, ap);
  va_end(ap);
  return n;
}

int
net_puts(const char *s) {
  if(s)
    net_write(0, s, strlen(s));
  net_write(0, "\n", 1);
  return 0;
}

void
net_perror(const char *s) {
  char buf[512];
  snprintf(buf, sizeof(buf), "%s: %s\n", s ? s : "", strerror(errno));
  net_write(0, buf, strlen(buf));
}

size_t
net_fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream) {
  (void)stream;
  if(size == 0 || nmemb == 0)
    return 0;
  size_t total = size * nmemb;
  ssize_t rc = net_write(0, ptr, total);
  if(rc <= 0)
    return 0;
  return (size_t)rc / size;
}

int
net_putc(int c, FILE *stream) {
  (void)stream;
  char ch = (char)c;
  net_write(0, &ch, 1);
  return c;
}

int
net_fflush(FILE *stream) {
  (void)stream;
  return 0;
}
