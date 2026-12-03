/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>

/* Per-owner lifecycle and memory ledger.
 *
 * The registry is deliberately independent from Kodi and from the allocator:
 * the runtime owns lifecycle transitions and accounting, while PS4RamHeap
 * stores an owner index in each arena block so a free on another thread is
 * credited to the add-on that allocated it.  Keeping this header standalone
 * also makes the quota rules testable on the host without the Orbis toolchain.
 */

namespace ps4owner
{
constexpr size_t kMaxOwners = 64;
constexpr size_t kMaxOwnerId = 96;

struct OwnerState
{
  char id[kMaxOwnerId]{};
  bool active{false};
  unsigned creates{0};
  unsigned destroys{0};
  unsigned instances{0};
  unsigned peakInstances{0};
  uint64_t bytes{0};
  uint64_t peakBytes{0};
  uint64_t softBytes{0};
  uint64_t hardBytes{0};
  uint64_t denied{0};
  uint64_t lastDeniedSize{0};
};

struct Transition
{
  bool duplicateCreate{false};
  bool orphanDestroy{false};
  bool orphanInstance{false};
  OwnerState snapshot{};
};

class Registry
{
public:
  /* Returns a stable index for the add-on ID, or -1 when the table is full.
   * Existing IDs are never moved, so an index stored in an allocation stays
   * valid until process exit. */
  int FindOrCreate(const char* id, bool* created = nullptr)
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    const char* key = Normalize(id);
    const int existing = FindLocked(key);
    if (existing >= 0)
    {
      if (created != nullptr)
        *created = false;
      return existing;
    }
    if (m_count >= kMaxOwners)
    {
      if (created != nullptr)
        *created = false;
      return -1;
    }

    OwnerState& owner = m_owners[m_count];
    owner = OwnerState{};
    std::strncpy(owner.id, key, kMaxOwnerId - 1);
    owner.id[kMaxOwnerId - 1] = '\0';
    if (created != nullptr)
      *created = true;
    return static_cast<int>(m_count++);
  }

  int Find(const char* id) const
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    return FindLocked(Normalize(id));
  }

  Transition CreateBegin(int index)
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    Transition transition;
    OwnerState* owner = AtLocked(index);
    if (owner == nullptr)
      return transition;
    transition.duplicateCreate = owner->active;
    owner->active = true;
    ++owner->creates;
    transition.snapshot = *owner;
    return transition;
  }

  Transition InstanceBegin(int index)
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    Transition transition;
    OwnerState* owner = AtLocked(index);
    if (owner == nullptr)
      return transition;
    ++owner->instances;
    if (owner->instances > owner->peakInstances)
      owner->peakInstances = owner->instances;
    transition.snapshot = *owner;
    return transition;
  }

  Transition InstanceEnd(int index)
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    Transition transition;
    OwnerState* owner = AtLocked(index);
    if (owner == nullptr)
      return transition;
    if (owner->instances == 0)
      transition.orphanInstance = true;
    else
      --owner->instances;
    transition.snapshot = *owner;
    return transition;
  }

  Transition Destroy(int index)
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    Transition transition;
    OwnerState* owner = AtLocked(index);
    if (owner == nullptr)
      return transition;
    if (!owner->active)
      transition.orphanDestroy = true;
    else
      owner->active = false;
    ++owner->destroys;
    transition.snapshot = *owner;
    return transition;
  }

  /* Hard quota admission.  Soft quota is reported through softHit and never
   * blocks the allocation.  A hard quota of zero means unlimited. */
  bool Admit(int index, uint64_t bytes, int* softHit = nullptr)
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (softHit != nullptr)
      *softHit = 0;
    OwnerState* owner = AtLocked(index);
    if (owner == nullptr)
      return true;

    const uint64_t projected =
        bytes > UINT64_MAX - owner->bytes ? UINT64_MAX : owner->bytes + bytes;
    if (owner->softBytes != 0 && projected > owner->softBytes && owner->bytes <= owner->softBytes &&
        softHit != nullptr)
    {
      *softHit = 1;
    }

    if (owner->hardBytes != 0 && projected > owner->hardBytes)
    {
      ++owner->denied;
      owner->lastDeniedSize = bytes;
      return false;
    }
    return true;
  }

  void Account(int index, int64_t delta)
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    OwnerState* owner = AtLocked(index);
    if (owner == nullptr)
      return;

    if (delta >= 0)
    {
      const uint64_t added = static_cast<uint64_t>(delta);
      owner->bytes = added > UINT64_MAX - owner->bytes ? UINT64_MAX : owner->bytes + added;
      if (owner->bytes > owner->peakBytes)
        owner->peakBytes = owner->bytes;
    }
    else
    {
      const uint64_t released = static_cast<uint64_t>(-delta);
      owner->bytes = released >= owner->bytes ? 0 : owner->bytes - released;
    }
  }

  void SetLimits(int index, uint64_t softBytes, uint64_t hardBytes)
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    OwnerState* owner = AtLocked(index);
    if (owner == nullptr)
      return;
    owner->softBytes = softBytes;
    owner->hardBytes = hardBytes;
  }

  bool Snapshot(int index, OwnerState* out) const
  {
    if (out == nullptr)
      return false;
    std::lock_guard<std::mutex> lock(m_mutex);
    const OwnerState* owner = AtLocked(index);
    if (owner == nullptr)
      return false;
    *out = *owner;
    return true;
  }

  size_t Count() const
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_count;
  }

  bool SnapshotAt(size_t position, OwnerState* out) const
  {
    if (out == nullptr)
      return false;
    std::lock_guard<std::mutex> lock(m_mutex);
    if (position >= m_count)
      return false;
    *out = m_owners[position];
    return true;
  }

  /* Test-only helper; the runtime never clears the registry. */
  void Reset()
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_count = 0;
    for (auto& owner : m_owners)
      owner = OwnerState{};
  }

private:
  static const char* Normalize(const char* id)
  {
    return (id != nullptr && id[0] != '\0') ? id : "?";
  }

  int FindLocked(const char* id) const
  {
    for (size_t i = 0; i < m_count; ++i)
    {
      if (std::strcmp(m_owners[i].id, id) == 0)
        return static_cast<int>(i);
    }
    return -1;
  }

  OwnerState* AtLocked(int index)
  {
    if (index < 0 || static_cast<size_t>(index) >= m_count)
      return nullptr;
    return &m_owners[index];
  }

  const OwnerState* AtLocked(int index) const
  {
    if (index < 0 || static_cast<size_t>(index) >= m_count)
      return nullptr;
    return &m_owners[index];
  }

  mutable std::mutex m_mutex;
  OwnerState m_owners[kMaxOwners]{};
  size_t m_count{0};
};

} // namespace ps4owner
