#pragma once

#include <stddef.h>
#include <stdio.h>
#include <sys/types.h>

/* Sony's network API is the only listener that survives the Orbis app
 * sandbox; the BSD socket syscalls are refused.  Commands keep their stdio
 * source, but output goes through one accepted client. */
int net_listen(unsigned short port);
int net_accept(int listen_fd);
void net_client(int fd);
void net_close_client(void);

ssize_t net_read(int fd, void *buf, size_t len);
ssize_t net_write(int fd, const void *buf, size_t len);
int net_printf(const char *fmt, ...);
int net_fprintf(FILE *stream, const char *fmt, ...);
int net_puts(const char *s);
void net_perror(const char *s);
size_t net_fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream);
int net_putc(int c, FILE *stream);
int net_fflush(FILE *stream);

#define printf net_printf
#define fprintf net_fprintf
#define puts net_puts
#define perror net_perror
#define fwrite net_fwrite
#define putc net_putc
#define fflush net_fflush
