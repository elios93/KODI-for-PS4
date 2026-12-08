/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#if defined(__ORBIS__)

#include "PS4SendfilePolicy.h"

#ifndef PS4_DIAG
#define PS4_DIAG 1
#endif

#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <fcntl.h>
#include <sys/statfs.h>

extern "C" int _fstatfs(int fd, struct statfs* fs);
#include <sys/select.h>
#include <sys/sendfile.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

namespace
{
constexpr size_t kBufferSize = 256 * 1024;

/* These PS4 vnode pagers can panic inside sendfile before returning an
 * error.  zftpd documents the same list; keep the fd-based mount check. */
bool TraceEnabled()
{
#if PS4_DIAG
  /* sendfile is on the file-serving path; do not probe the marker for every
   * call.  The diagnostic marker is created before Kodi starts. */
  static const bool enabled = access("/data/kodi-ps4/sendfile-trace", F_OK) == 0;
  return enabled;
#else
  return false;
#endif
}

void Trace(const char* format, ...)
{
  if (!TraceEnabled())
    return;
#if PS4_DIAG
  const int fd = open("/data/kodi-ps4/sendfile.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
  if (fd < 0)
    return;
  char line[256];
  va_list args;
  va_start(args, format);
  const int length = std::vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  if (length > 0)
    (void)write(fd, line, static_cast<size_t>(length < static_cast<int>(sizeof(line)) ? length : sizeof(line) - 1));
  close(fd);
#else
  (void)format;
#endif
}

const char* MountName(int fd, bool& unsafe)
{
  struct statfs fs = {};
  if (_fstatfs(fd, &fs) != 0)
  {
    unsafe = true;
    return "fstatfs-failed";
  }
  static const char* const unsafeNames[] = {"exfatfs", "exfat", "msdosfs", "nullfs", "pfsmnt", "pfs"};
  unsafe = fs.f_fstypename[0] == '\0';
  for (const char* name : unsafeNames)
  {
    if (std::strncmp(fs.f_fstypename, name, sizeof(fs.f_fstypename)) == 0)
    {
      unsafe = true;
      break;
    }
  }
  static _Thread_local char name[sizeof(fs.f_fstypename) + 1];
  std::strncpy(name, fs.f_fstypename, sizeof(fs.f_fstypename));
  name[sizeof(fs.f_fstypename)] = '\0';
  return name;
}

int SendAll(int socket, const void* data, size_t size)
{
  const char* cursor = static_cast<const char*>(data);
  size_t sent = 0;
  while (sent < size)
  {
    /* sendfile() SF_* flags are not send() MSG_* flags: SF_NODISKIO is
     * MSG_OOB on BSD sockets.  The wrapper only translates data, so send
     * without flags (SIGPIPE is ignored process-wide). */
    const ssize_t rc = send(socket, cursor + sent, size - sent, 0);
    if (rc < 0)
    {
      if (errno == EINTR)
        continue;
      return -1;
    }
    if (rc == 0)
    {
      errno = EIO;
      return -1;
    }
    sent += static_cast<size_t>(rc);
  }
  return 0;
}

int BufferedSendfile(int fd,
                     int socket,
                     off_t offset,
                     size_t nbytes,
                     struct sf_hdtr* hdtr,
                     off_t* sbytes)
{
  if (sbytes == nullptr)
  {
    errno = EINVAL;
    return -1;
  }
  *sbytes = 0;

  /* CPython 3.14 only sets sf.headers/sf.trailers to NULL and leaves
   * hdr_cnt/trl_cnt uninitialized when the caller passes no headers or
   * trailers (Modules/posixmodule.c, os_sendfile_impl).  The kernel treats
   * a NULL vector as zero entries; do the same instead of walking a NULL
   * pointer with a stack-garbage count (SIGSEGV at 0x19324e, am). */
  const int headerCount =
      hdtr != nullptr ? PS4SendfileVectorCount(hdtr->headers, hdtr->hdr_cnt) : 0;
  for (int i = 0; i < headerCount; ++i)
  {
    if (SendAll(socket, hdtr->headers[i].iov_base, hdtr->headers[i].iov_len) != 0)
      return -1;
  }

  char* buffer = static_cast<char*>(std::malloc(kBufferSize));
  if (buffer == nullptr)
  {
    errno = ENOMEM;
    return -1;
  }

  off_t sent = 0;
  int result = 0;
  bool partiallySent = false;
  while (static_cast<size_t>(sent) < nbytes)
  {
    const size_t remaining = nbytes - static_cast<size_t>(sent);
    const size_t chunk = remaining < kBufferSize ? remaining : kBufferSize;
    ssize_t read = pread(fd, buffer, chunk, offset + sent);
    if (read < 0)
    {
      if (errno == EINTR)
        continue;
      result = -1;
      break;
    }
    if (read == 0)
      break;

    ssize_t written = 0;
    while (written < read)
    {
      const ssize_t rc = send(socket, buffer + written, static_cast<size_t>(read - written), 0);
      if (rc < 0)
      {
        if (errno == EINTR)
          continue;
        /* Non-blocking socket or SO_SNDTIMEO: report the bytes already
         * sent so the caller can retry from offset + sbytes. */
        if (errno == EAGAIN || errno == EWOULDBLOCK)
        {
          partiallySent = true;
          break;
        }
        result = -1;
        break;
      }
      if (rc == 0)
      {
        errno = EIO;
        result = -1;
        break;
      }
      written += rc;
    }
    sent += written;
    if (result != 0 || written < read)
      break;
  }

  std::free(buffer);
  *sbytes = sent;
  const int trailerCount =
      hdtr != nullptr ? PS4SendfileVectorCount(hdtr->trailers, hdtr->trl_cnt) : 0;
  if (result == 0 && !partiallySent)
  {
    for (int i = 0; i < trailerCount; ++i)
    {
      if (SendAll(socket, hdtr->trailers[i].iov_base, hdtr->trailers[i].iov_len) != 0)
      {
        result = -1;
        break;
      }
    }
  }
  return result;
}
} // namespace

extern "C" int __real_sendfile(int fd,
                               int socket,
                               off_t offset,
                               size_t nbytes,
                               struct sf_hdtr* hdtr,
                               off_t* sbytes,
                               int flags);

extern "C" int __wrap_sendfile(int fd,
                               int socket,
                               off_t offset,
                               size_t nbytes,
                               struct sf_hdtr* hdtr,
                               off_t* sbytes,
                               int flags)
{
  bool unsafe = false;
  const char* mount = MountName(fd, unsafe);
#if PS4_DIAG
  const bool forceBuffered = access("/data/kodi-ps4/sendfile-force-buffered", F_OK) == 0;
#else
  const bool forceBuffered = false;
#endif
  const int traceHeaders =
      hdtr != nullptr ? PS4SendfileVectorCount(hdtr->headers, hdtr->hdr_cnt) : 0;
  const int traceTrailers =
      hdtr != nullptr ? PS4SendfileVectorCount(hdtr->trailers, hdtr->trl_cnt) : 0;
  Trace("call mount=%s unsafe=%d force=%d fd=%d sock=%d nbytes=%zu hdtr=%p hdr=%p/%d trl=%p/%d\n",
        mount, unsafe ? 1 : 0, forceBuffered ? 1 : 0, fd, socket, nbytes,
        static_cast<void*>(hdtr), hdtr ? static_cast<void*>(hdtr->headers) : nullptr,
        traceHeaders, hdtr ? static_cast<void*>(hdtr->trailers) : nullptr, traceTrailers);
  if (unsafe || forceBuffered)
  {
    const int rc = BufferedSendfile(fd, socket, offset, nbytes, hdtr, sbytes);
    Trace("buffered rc=%d errno=%d sbytes=%lld\n", rc, errno,
          sbytes ? static_cast<long long>(*sbytes) : -1LL);
    return rc;
  }
  const int rc = __real_sendfile(fd, socket, offset, nbytes, hdtr, sbytes, flags);
  Trace("kernel rc=%d errno=%d sbytes=%lld\n", rc, errno,
        sbytes ? static_cast<long long>(*sbytes) : -1LL);
  return rc;
}

#endif // defined(__ORBIS__)
