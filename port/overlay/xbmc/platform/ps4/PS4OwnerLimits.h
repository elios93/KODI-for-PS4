/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

/* Owner quota configuration.
 *
 * The file is read from /data/kodi-ps4/owner-limits.conf when an owner is
 * created.  This header is standalone so the precedence rules can be tested
 * on the host without Kodi or the Orbis toolchain.
 *
 * Keys (MiB, 0 = unlimited):
 *   default_soft_mb / default_hard_mb
 *   <prefix>.soft_mb / <prefix>.hard_mb      (pvr, game, script, ...)
 *   <addon.id>.soft_mb / <addon.id>.hard_mb  (exact ID)
 *
 * Precedence per field: exact ID > prefix > default_* > code default.
 */

namespace ps4owner
{
constexpr uint64_t kLimitMegabyte = 1024ULL * 1024ULL;

struct LimitEntry
{
  std::string key;
  uint64_t megabytes{0};
};

inline std::string TrimCopy(const std::string& value)
{
  const auto notSpace = [](unsigned char character) { return std::isspace(character) == 0; };
  auto begin = std::find_if(value.begin(), value.end(), notSpace);
  auto end = std::find_if(value.rbegin(), value.rend(), notSpace).base();
  if (begin >= end)
    return {};
  return std::string(begin, end);
}

inline bool StartsWith(const std::string& value, const char* prefix)
{
  const size_t length = std::strlen(prefix);
  return value.size() >= length && value.compare(0, length, prefix) == 0;
}

inline std::string OwnerPrefix(const std::string& id)
{
  const size_t dot = id.find('.');
  return dot == std::string::npos ? id : id.substr(0, dot);
}

inline bool LookupLimit(const std::vector<LimitEntry>& entries,
                        const std::string& key,
                        uint64_t* megabytes)
{
  for (const auto& entry : entries)
  {
    if (entry.key == key)
    {
      *megabytes = entry.megabytes;
      return true;
    }
  }
  return false;
}

/* Generic defaults.  They are only a starting point; the file can override
 * them per type or per exact add-on without a rebuild. */
inline void ApplyOwnerLimitDefaults(const std::string& id, uint64_t* softMb, uint64_t* hardMb)
{
  *softMb = 64;
  *hardMb = 128;
  if (StartsWith(id, "pvr."))
  {
    *softMb = 96;
    *hardMb = 160;
  }
  else if (StartsWith(id, "game."))
  {
    *softMb = 96;
    *hardMb = 192;
  }
  else if (StartsWith(id, "inputstream."))
  {
    *softMb = 96;
    *hardMb = 192;
  }
}

inline uint64_t ResolveLimitField(const std::vector<LimitEntry>& entries,
                                  const std::string& exactKey,
                                  const std::string& prefixKey,
                                  const std::string& defaultKey,
                                  uint64_t fallback)
{
  uint64_t value = 0;
  if (LookupLimit(entries, exactKey, &value))
    return value;
  if (LookupLimit(entries, prefixKey, &value))
    return value;
  if (LookupLimit(entries, defaultKey, &value))
    return value;
  return fallback;
}

inline void ResolveOwnerLimits(const std::string& id,
                               const std::vector<LimitEntry>& entries,
                               uint64_t* softBytes,
                               uint64_t* hardBytes)
{
  uint64_t softMb = 64;
  uint64_t hardMb = 128;
  ApplyOwnerLimitDefaults(id, &softMb, &hardMb);

  const std::string prefix = OwnerPrefix(id);
  softMb =
      ResolveLimitField(entries, id + ".soft_mb", prefix + ".soft_mb", "default_soft_mb", softMb);
  hardMb =
      ResolveLimitField(entries, id + ".hard_mb", prefix + ".hard_mb", "default_hard_mb", hardMb);

  if (softMb > 2048)
    softMb = 2048;
  if (hardMb > 4096)
    hardMb = 4096;
  if (hardMb != 0 && hardMb < softMb)
    hardMb = softMb;

  *softBytes = softMb * kLimitMegabyte;
  *hardBytes = hardMb * kLimitMegabyte;
}

inline bool ParseOwnerLimitFile(const char* path, std::vector<LimitEntry>* entries)
{
  if (path == nullptr || entries == nullptr)
    return false;

  FILE* file = std::fopen(path, "r");
  if (file == nullptr)
    return false;

  char line[256];
  while (std::fgets(line, sizeof(line), file) != nullptr)
  {
    std::string text(line);
    const size_t comment = text.find_first_of("#;");
    if (comment != std::string::npos)
      text.erase(comment);
    const size_t equals = text.find('=');
    if (equals == std::string::npos)
      continue;

    std::string key = TrimCopy(text.substr(0, equals));
    std::string value = TrimCopy(text.substr(equals + 1));
    if (key.empty() || value.empty())
      continue;
    if (value[0] == '-')
      continue;

    char* end = nullptr;
    const unsigned long long parsed = std::strtoull(value.c_str(), &end, 10);
    if (end == value.c_str() || *end != '\0')
      continue;
    entries->push_back({key, static_cast<uint64_t>(parsed)});
  }
  std::fclose(file);
  return true;
}

inline void LoadOwnerLimits(const char* path,
                            const std::string& id,
                            uint64_t* softBytes,
                            uint64_t* hardBytes)
{
  std::vector<LimitEntry> entries;
  ParseOwnerLimitFile(path, &entries);
  ResolveOwnerLimits(id, entries, softBytes, hardBytes);
}

} // namespace ps4owner
