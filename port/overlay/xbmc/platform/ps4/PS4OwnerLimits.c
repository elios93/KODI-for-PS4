/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "PS4OwnerLimits.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PS4OWNER_MEGABYTE (1024ULL * 1024ULL)

static int starts_with(const char* value, const char* prefix)
{
  const size_t length = strlen(prefix);
  return strlen(value) >= length && strncmp(value, prefix, length) == 0;
}

static void apply_defaults(const char* id, uint64_t* softMb, uint64_t* hardMb)
{
  *softMb = 64;
  *hardMb = 128;
  if (starts_with(id, "pvr."))
  {
    *softMb = 96;
    *hardMb = 160;
  }
  else if (starts_with(id, "game."))
  {
    *softMb = 96;
    *hardMb = 192;
  }
  else if (starts_with(id, "inputstream."))
  {
    *softMb = 96;
    *hardMb = 192;
  }
}

static int lookup_limit(const struct ps4owner_limit_entry* entries, int count, const char* key,
                        uint64_t* megabytes)
{
  int i;
  for (i = 0; i < count; ++i)
  {
    if (strcmp(entries[i].key, key) == 0)
    {
      *megabytes = entries[i].megabytes;
      return 1;
    }
  }
  return 0;
}

static uint64_t resolve_field(const struct ps4owner_limit_entry* entries, int count,
                              const char* exactKey, const char* prefixKey, const char* defaultKey,
                              uint64_t fallback)
{
  uint64_t value = 0;
  if (lookup_limit(entries, count, exactKey, &value))
    return value;
  if (lookup_limit(entries, count, prefixKey, &value))
    return value;
  if (lookup_limit(entries, count, defaultKey, &value))
    return value;
  return fallback;
}

void ps4owner_resolve_limits(const char* id, const struct ps4owner_limit_entry* entries,
                             int count, uint64_t* softBytes, uint64_t* hardBytes)
{
  uint64_t softMb = 64;
  uint64_t hardMb = 128;
  apply_defaults(id, &softMb, &hardMb);

  char exactKey[PS4OWNER_MAX_KEY];
  char prefixKey[PS4OWNER_MAX_KEY];
  const char* dot = strchr(id, '.');
  const size_t prefixLen = dot != NULL ? (size_t)(dot - id) : strlen(id);

  snprintf(exactKey, sizeof(exactKey), "%s.soft_mb", id);
  snprintf(prefixKey, sizeof(prefixKey), "%.*s.soft_mb", (int)prefixLen, id);
  softMb = resolve_field(entries, count, exactKey, prefixKey, "default_soft_mb", softMb);

  snprintf(exactKey, sizeof(exactKey), "%s.hard_mb", id);
  snprintf(prefixKey, sizeof(prefixKey), "%.*s.hard_mb", (int)prefixLen, id);
  hardMb = resolve_field(entries, count, exactKey, prefixKey, "default_hard_mb", hardMb);

  if (softMb > 2048)
    softMb = 2048;
  if (hardMb > 4096)
    hardMb = 4096;
  if (hardMb != 0 && hardMb < softMb)
    hardMb = softMb;

  *softBytes = softMb * PS4OWNER_MEGABYTE;
  *hardBytes = hardMb * PS4OWNER_MEGABYTE;
}

/* Trim leading/trailing whitespace in place; returns the trimmed start. */
static char* trim(char* text)
{
  while (*text != '\0' && isspace((unsigned char)*text))
    ++text;
  char* end = text + strlen(text);
  while (end > text && isspace((unsigned char)end[-1]))
  {
    --end;
    *end = '\0';
  }
  return text;
}

int ps4owner_parse_limit_file(const char* path, struct ps4owner_limit_entry* entries,
                              int maxEntries)
{
  if (path == NULL || entries == NULL || maxEntries <= 0)
    return -1;
  FILE* file = fopen(path, "r");
  if (file == NULL)
    return -1;

  int count = 0;
  char line[256];
  while (fgets(line, sizeof(line), file) != NULL)
  {
    char* text = line;
    char* comment = strpbrk(text, "#;");
    if (comment != NULL)
      *comment = '\0';
    char* equals = strchr(text, '=');
    if (equals == NULL)
      continue;
    *equals = '\0';
    char* key = trim(text);
    char* valueText = trim(equals + 1);
    if (key[0] == '\0' || valueText[0] == '\0' || valueText[0] == '-')
      continue;
    if (strlen(key) >= PS4OWNER_MAX_KEY)
      continue;

    char* end = NULL;
    const unsigned long long parsed = strtoull(valueText, &end, 10);
    if (end == valueText || *end != '\0')
      continue;
    if (count < maxEntries)
    {
      strcpy(entries[count].key, key);
      entries[count].megabytes = (uint64_t)parsed;
      ++count;
    }
  }
  fclose(file);
  return count;
}

void ps4owner_load_limits(const char* path, const char* id, uint64_t* softBytes,
                          uint64_t* hardBytes)
{
  struct ps4owner_limit_entry entries[PS4OWNER_MAX_ENTRIES];
  const int count = ps4owner_parse_limit_file(path, entries, PS4OWNER_MAX_ENTRIES);
  ps4owner_resolve_limits(id, entries, count < 0 ? 0 : count, softBytes, hardBytes);
}
