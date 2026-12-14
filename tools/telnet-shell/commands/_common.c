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

#include <stdint.h>
#include <stdio.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "_common.h"


/**
 * Return the current working directory of the calling process.
 **/
char*
get_workdir(void) {
  return getenv("PWD");
}


#define ispathsep(ch)   ((ch) == '/' || (ch) == '\\')
#define iseos(ch)       ((ch) == '\0')
#define ispathend(ch)   (ispathsep(ch) || iseos(ch))


/**
 * Normalize a path.
 *
 * Inspired by https://gist.github.com/starwing/2761647
 **/
char *normpath(const char *in, char *buf, size_t bufsize) {
  char *pos[PATH_MAX];
  char **top = pos;
  char *head = buf;
  int isabs = ispathsep(*in);

  if(isabs && bufsize) {
    *buf++ = '/';
    bufsize--;
  }
  
  *top++ = buf;

  while(!iseos(*in)) {
    while(ispathsep(*in)) {
      ++in;
    }
    
    if(iseos(*in)) {
      break;
    }
    
    if(memcmp(in, ".", 1) == 0 && ispathend(in[1])) {
      ++in;
      continue;
    }

    if(memcmp(in, "..", 2) == 0 && ispathend(in[2])) {
      in += 2;
      
      if(top != pos + 1) {
	buf = *--top;
	
      } else if(isabs) {
	buf = top[-1];
	
      } else {
	strncpy(buf, "../", bufsize);
	buf += 3;
	bufsize -= 3;
      }
      
      continue;
    }

    if(top - pos >= PATH_MAX) {
      return NULL;
    }
    
    *top++ = buf;
    
    while(!ispathend(*in) && bufsize) {
      *buf++ = *in++;
      bufsize--;
    }
    
    if(ispathsep(*in) && bufsize) {
      *buf++ = '/';
      bufsize--;
    }
  }

  *buf = '\0';
  
  if(*head == '\0') {
    strcpy(head, "./");
  }
  
  return head;
}


/**
 * Return an absolute path.
 **/
char *
abspath(const char *relpath) {
  char buf[PATH_MAX];
  
  if(relpath[0] == '/') {
    strncpy(buf, relpath, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
  } else {
    snprintf(buf, sizeof(buf), "%s/%s", get_workdir(), relpath);
  }
  
  char *ap = malloc(PATH_MAX);
  if(!ap) {
    return NULL;
  }
  return normpath(buf, ap, PATH_MAX);
}


/**
 * Dump a memory region to stdout
 **/
void
hexdump(void *data, size_t size) {

  for(int i=0; i<size; i+=16) {
    uint8_t *buf = (uint8_t*)data+i;
    int n = i + 16 < size ? 16 : size % 16;
    
    printf("%08x  ", i);
    
    for(int j=0; j<n; j++) {
      printf("%02x ", buf[j]);
    }

    for(int j=n; j<16; j++) {
      printf("   ");
    }

    printf("| ");
    
    for(int j=0; j<n; j++) {
      if(isblank(buf[j])) {
	printf(" ");
 
      } else if(!isprint(buf[j])) {
	printf(".");
 
      } else {
	printf("%c", buf[j]);
      }
    }
    printf("\n");
  }
}

#if defined(__ORBIS__)
/* Issue __sysctl (202) directly: OpenOrbis' sysctl()/sysctlbyname() are
 * stubs returning -1 without touching errno, which made ps/sysctl in this
 * shell silently print nothing.  FreeBSD fast syscalls restore none of
 * r8-r11/rcx, so all six argument registers are pinned explicitly.
 * Same pattern as PS4KState's RawSysctl in the Kodi runtime. */
static long
shell_raw_sysctl(const int *mib, unsigned int len, void *oldp, size_t *oldlenp,
                 const void *newp, size_t newlen)
{
  register long r10 __asm__("r10") = (long)oldlenp;
  register long r8 __asm__("r8") = (long)newp;
  register long r9 __asm__("r9") = (long)newlen;
  long rax = 202;
  long rdx = (long)oldp;
  long rdi = (long)mib;
  long rsi = len;
  unsigned char failed = 0;
  __asm__ volatile("syscall\n\tsetc %1"
                   : "+a"(rax), "=qm"(failed), "+d"(rdx), "+r"(r10), "+r"(r8),
                     "+r"(r9), "+D"(rdi), "+S"(rsi)
                   :
                   : "rcx", "r11", "memory", "cc");
  return failed ? -rax : 0;
}

int
shell_sysctl(const int *mib, unsigned int len, void *oldp, size_t *oldlenp,
             const void *newp, size_t newlen)
{
  long result = shell_raw_sysctl(mib, len, oldp, oldlenp, newp, newlen);
  if (result != 0)
  {
    errno = (int)-result;
    return -1;
  }
  return 0;
}

int
shell_sysctlbyname(const char *name, void *oldp, size_t *oldlenp,
                   const void *newp, size_t newlen)
{
  int path[32];
  const int name2oid[] = {0, 3}; /* CTL_SYSCTL, CTL_SYSCTL_NAME2OID */
  size_t pathlen = sizeof(path);

  if (name == NULL)
  {
    errno = EFAULT;
    return -1;
  }
  if (shell_sysctl(name2oid, 2, path, &pathlen, name, strlen(name) + 1) != 0)
    return -1;
  unsigned int count = (unsigned int)(pathlen / sizeof(int));
  if (count == 0 || count > 32)
  {
    errno = EINVAL;
    return -1;
  }
  return shell_sysctl(path, count, oldp, oldlenp, newp, newlen);
}
#else
int
shell_sysctl(const int *mib, unsigned int len, void *oldp, size_t *oldlenp,
             const void *newp, size_t newlen)
{
  (void)mib; (void)len; (void)oldp; (void)oldlenp; (void)newp; (void)newlen;
  errno = ENOSYS;
  return -1;
}

int
shell_sysctlbyname(const char *name, void *oldp, size_t *oldlenp,
                   const void *newp, size_t newlen)
{
  (void)name; (void)oldp; (void)oldlenp; (void)newp; (void)newlen;
  errno = ENOSYS;
  return -1;
}
#endif

