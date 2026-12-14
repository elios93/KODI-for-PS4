#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/time.h>
#include <unistd.h>

#include "_common.h"

/* FreeBSD 9 kinfo_proc (amd64) field offsets, as calibrated on the console
 * for the Kodi runtime's kernel-state dump (PS4KState.cpp).  The record
 * stride is not assumed: the first int of the sysctl result carries each
 * record's own size. */
#define PS_OFF_PID   72
#define PS_OFF_PPID  76
#define PS_OFF_PGID  80
#define PS_OFF_SID   88
#define PS_OFF_STAT  388
#define PS_OFF_NAME  394

static int
read_int(const unsigned char *record, int offset)
{
  int value = 0;
  memcpy(&value, record + offset, sizeof(value));
  return value;
}

int
main_ps(int argc, char** argv) {
  int mib[3] = {1, 14, 0}; /* CTL_KERN, KERN_PROC, KERN_PROC_ALL */
  size_t len = 0;
  unsigned char *buf;
  int record_size = 0;
  size_t count, i;

  (void)argc;
  (void)argv;

  if (shell_sysctl(mib, 3, NULL, &len, NULL, 0) != 0 || len == 0)
  {
    perror("ps: kern.proc.all size");
    return EXIT_FAILURE;
  }
  buf = malloc(len);
  if (buf == NULL)
  {
    perror("ps: malloc");
    return EXIT_FAILURE;
  }
  if (shell_sysctl(mib, 3, buf, &len, NULL, 0) != 0)
  {
    perror("ps: kern.proc.all");
    free(buf);
    return EXIT_FAILURE;
  }
  if (len >= sizeof(record_size))
    memcpy(&record_size, buf, sizeof(record_size));
  if (record_size < 1024 || record_size > 4096)
  {
    printf("ps: unexpected record size %d (%zu bytes)\n", record_size, len);
    free(buf);
    return EXIT_FAILURE;
  }
  count = len / (size_t)record_size;

  printf("     PID    PPID    PGID     SID  STAT   Name\n");
  for (i = 0; i < count; i++)
  {
    const unsigned char *rec = buf + i * (size_t)record_size;
    char name[17];
    int pid = read_int(rec, PS_OFF_PID);
    int ppid = read_int(rec, PS_OFF_PPID);
    int pgid = read_int(rec, PS_OFF_PGID);
    int sid = read_int(rec, PS_OFF_SID);
    int stat = rec[PS_OFF_STAT];
    memcpy(name, rec + PS_OFF_NAME, 16);
    name[16] = '\0';
    for (int j = 0; j < 16; j++)
    {
      if (name[j] == '\0')
        break;
      if (name[j] < 0x20 || name[j] > 0x7e)
        name[j] = '?';
    }
    printf("%8d %8d %8d %8d %5d   %s\n", pid, ppid, pgid, sid, stat, name);
  }
  free(buf);

  return 0;
}
