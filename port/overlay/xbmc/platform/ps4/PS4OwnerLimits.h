/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

/* Owner quota configuration (C core, C++ wrappers below).
 *
 * The file is read from /data/kodi-ps4/owner-limits.conf when an owner is
 * created.  Keys (MiB, 0 = unlimited):
 *   default_soft_mb / default_hard_mb
 *   <prefix>.soft_mb / <prefix>.hard_mb      (pvr, game, script, ...)
 *   <addon.id>.soft_mb / <addon.id>.hard_mb  (exact ID)
 *
 * Precedence per field: exact ID > prefix > default_* > code default.
 * Entries are bounded (PS4OWNER_MAX_ENTRIES, PS4OWNER_MAX_KEY): a real
 * owner-limits.conf has a handful of lines; excess lines/keys are
 * ignored instead of allocating. */

#define PS4OWNER_MAX_ENTRIES 256
#define PS4OWNER_MAX_KEY 128

#ifdef __cplusplus
extern "C" {
#endif

struct ps4owner_limit_entry
{
  char key[PS4OWNER_MAX_KEY];
  uint64_t megabytes;
};

/* Parse a limits file into entries[] (at most maxEntries).  Returns the
 * number of entries stored, or -1 when the file cannot be opened. */
int ps4owner_parse_limit_file(const char* path, struct ps4owner_limit_entry* entries,
                              int maxEntries);

/* Resolve soft/hard byte limits for an add-on id; 0 = unlimited. */
void ps4owner_resolve_limits(const char* id, const struct ps4owner_limit_entry* entries,
                             int count, uint64_t* softBytes, uint64_t* hardBytes);

/* Convenience: parse + resolve in one call. */
void ps4owner_load_limits(const char* path, const char* id, uint64_t* softBytes,
                          uint64_t* hardBytes);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
#include <string>
#include <vector>

namespace ps4owner
{

struct LimitEntry
{
  std::string key;
  uint64_t megabytes{0};
};

inline bool ParseOwnerLimitFile(const char* path, std::vector<LimitEntry>* entries)
{
  struct ps4owner_limit_entry buffer[PS4OWNER_MAX_ENTRIES];
  const int count = ps4owner_parse_limit_file(path, buffer, PS4OWNER_MAX_ENTRIES);
  if (count < 0)
    return false;
  entries->clear();
  for (int i = 0; i < count; ++i)
    entries->push_back({buffer[i].key, buffer[i].megabytes});
  return true;
}

inline void ResolveOwnerLimits(const std::string& id, const std::vector<LimitEntry>& entries,
                               uint64_t* softBytes, uint64_t* hardBytes)
{
  std::vector<struct ps4owner_limit_entry> buffer;
  buffer.reserve(entries.size());
  for (const LimitEntry& entry : entries)
  {
    struct ps4owner_limit_entry item = {};
    const size_t len = entry.key.size() < sizeof(item.key) - 1 ? entry.key.size() : sizeof(item.key) - 1;
    for (size_t i = 0; i < len; ++i)
      item.key[i] = entry.key[i];
    item.megabytes = entry.megabytes;
    buffer.push_back(item);
  }
  ps4owner_resolve_limits(id.c_str(), buffer.data(), (int)buffer.size(), softBytes, hardBytes);
}

inline void LoadOwnerLimits(const char* path, const std::string& id, uint64_t* softBytes,
                            uint64_t* hardBytes)
{
  ps4owner_load_limits(path, id.c_str(), softBytes, hardBytes);
}

} // namespace ps4owner
#endif
