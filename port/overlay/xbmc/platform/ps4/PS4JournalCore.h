/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

/* Pure formatting and segment policy for the PS4 journal. No Kodi or
 * platform dependencies, so host tests can exercise the bounds directly.
 * Entry layout (one line per entry):
 *   ts=<wall_ms> up=<mono_ms> boot=<id> prio=<0..7> unit=<token> tid=<hex> seq=<n> <msg>
 * Priorities follow syslog: 0 emerg .. 3 err, 4 warn, 6 info, 7 debug. */

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ps4journal
{

inline constexpr size_t kSegmentBytes = 4u << 20; /* rotate segment at 4 MiB */
inline constexpr int kMaxSegments = 8;            /* bounded ring of segment slots */
inline constexpr size_t kMaxLineBytes = 1024;     /* longest entry, excluding NUL */
inline constexpr size_t kMaxBootBytes = 32;
inline constexpr size_t kMaxUnitBytes = 48;

inline int ClampPriority(int priority)
{
  if (priority < 0)
    return 0;
  if (priority > 7)
    return 7;
  return priority;
}

inline bool ShouldRotate(size_t segmentSize, size_t lineBytes)
{
  if (segmentSize == 0)
    return false;
  return segmentSize >= kSegmentBytes || lineBytes >= kSegmentBytes ||
         segmentSize > kSegmentBytes - lineBytes;
}

inline int NextSegment(int segment)
{
  if (segment < 0 || segment >= kMaxSegments)
    return 0;
  return (segment + 1) % kMaxSegments;
}

inline int SegmentName(int slot, char* out, size_t outSize)
{
  if (out == nullptr || outSize == 0 || slot < 0 || slot >= kMaxSegments)
    return -1;
  const int written = std::snprintf(out, outSize, "journal.%06d.log", slot);
  if (written < 0 || static_cast<size_t>(written) >= outSize)
    return -1;
  return written;
}

/* Sanitize a token into a bounded buffer: alphanumerics and -._ survive,
 * everything else becomes '_'. NUL-terminates when capacity allows. */
inline void SanitizeToken(char* dst, size_t dstSize, const char* src, size_t srcLen)
{
  if (dst == nullptr || dstSize == 0)
    return;
  const size_t limit = dstSize - 1;
  size_t out = 0;
  if (src != nullptr)
  {
    for (size_t i = 0; i < srcLen && src[i] != '\0' && out < limit; ++i)
    {
      const char c = src[i];
      const bool keep = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_';
      dst[out++] = keep ? c : '_';
    }
  }
  dst[out] = '\0';
}

inline int FormatEntry(char* out, size_t outSize, uint64_t wallMs, uint64_t monoMs,
                       const char* bootId, int priority, const char* unit, uint64_t tid,
                       uint64_t seq, const char* msg, size_t msgLen)
{
  if (out == nullptr || outSize == 0 || bootId == nullptr || unit == nullptr)
    return -1;

  char boot[kMaxBootBytes + 1];
  char unitToken[kMaxUnitBytes + 1];
  SanitizeToken(boot, sizeof(boot), bootId, std::strlen(bootId));
  SanitizeToken(unitToken, sizeof(unitToken), unit, std::strlen(unit));

  const int headerLen = std::snprintf(out, outSize, "ts=%llu up=%llu boot=%s prio=%d "
                                                     "unit=%s tid=%llx seq=%llu",
                                      static_cast<unsigned long long>(wallMs),
                                      static_cast<unsigned long long>(monoMs), boot,
                                      ClampPriority(priority), unitToken,
                                      static_cast<unsigned long long>(tid),
                                      static_cast<unsigned long long>(seq));
  if (headerLen < 0 || static_cast<size_t>(headerLen) >= outSize)
    return -1;

  /* Reserve one byte for the newline; the NUL sits after it. */
  size_t cap = outSize - 1;
  if (cap > kMaxLineBytes - 1)
    cap = kMaxLineBytes - 1;
  if (static_cast<size_t>(headerLen) + 1 >= cap)
    return -1;

  size_t total = static_cast<size_t>(headerLen);
  out[total++] = ' ';
  if (msg != nullptr)
  {
    size_t msgBound = 0;
    while (msgBound < msgLen && msg[msgBound] != '\0')
      ++msgBound;
    for (size_t i = 0; i < msgBound && total < cap; ++i)
    {
      const char c = msg[i];
      out[total++] = (c == '\n' || c == '\r') ? ' ' : c;
    }
  }
  out[total++] = '\n';
  out[total] = '\0';
  return static_cast<int>(total);
}

} // namespace ps4journal
