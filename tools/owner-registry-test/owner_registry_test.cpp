// Host test for the PS4 owner ledger and quota rules.
// Build and run with ASan/UBSan:
//   ./scripts/test-owner-registry.sh
//
// The runtime installs the same header; the test keeps the rules independent
// from Kodi and from the Orbis toolchain.

#include "PS4OwnerRegistry.h"
#include "PS4OwnerLimits.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

constexpr uint64_t kMb = 1024ULL * 1024ULL;

void LifecycleTest() {
  ps4owner::Registry registry;

  bool created = false;
  const int index = registry.FindOrCreate("pvr.test", &created);
  assert(index >= 0);
  assert(created);

  assert(registry.FindOrCreate("pvr.test", &created) == index);
  assert(!created);

  auto transition = registry.CreateBegin(index);
  assert(!transition.duplicateCreate);
  assert(transition.snapshot.active);
  assert(transition.snapshot.creates == 1);

  transition = registry.CreateBegin(index);
  assert(transition.duplicateCreate);
  assert(transition.snapshot.creates == 2);

  transition = registry.InstanceBegin(index);
  assert(transition.snapshot.instances == 1);
  transition = registry.InstanceBegin(index);
  assert(transition.snapshot.instances == 2);
  assert(transition.snapshot.peakInstances == 2);

  transition = registry.InstanceEnd(index);
  assert(!transition.orphanInstance);
  assert(transition.snapshot.instances == 1);
  transition = registry.InstanceEnd(index);
  assert(!transition.orphanInstance);
  assert(transition.snapshot.instances == 0);
  transition = registry.InstanceEnd(index);
  assert(transition.orphanInstance);

  transition = registry.Destroy(index);
  assert(!transition.orphanDestroy);
  assert(!transition.snapshot.active);
  assert(transition.snapshot.destroys == 1);
  transition = registry.Destroy(index);
  assert(transition.orphanDestroy);
  assert(transition.snapshot.destroys == 2);

  ps4owner::OwnerState snapshot;
  assert(registry.Snapshot(index, &snapshot));
  assert(std::strcmp(snapshot.id, "pvr.test") == 0);
  assert(registry.Count() == 1);
}

void QuotaTest() {
  ps4owner::Registry registry;
  const int index = registry.FindOrCreate("script.test");
  assert(index >= 0);
  registry.SetLimits(index, 64 * kMb, 128 * kMb);

  int soft = 0;
  assert(registry.Admit(index, 32 * kMb, &soft));
  assert(soft == 0);
  registry.Account(index, static_cast<int64_t>(32 * kMb));

  ps4owner::OwnerState snapshot;
  assert(registry.Snapshot(index, &snapshot));
  assert(snapshot.bytes == 32 * kMb);
  assert(snapshot.peakBytes == 32 * kMb);

  // Cross the soft floor: allowed, but reported.
  assert(registry.Admit(index, 40 * kMb, &soft));
  assert(soft == 1);
  registry.Account(index, static_cast<int64_t>(40 * kMb));

  // Cross the hard ceiling: denied and counted.
  soft = 0;
  assert(!registry.Admit(index, 60 * kMb, &soft));
  assert(soft == 0);
  assert(registry.Snapshot(index, &snapshot));
  assert(snapshot.denied == 1);
  assert(snapshot.lastDeniedSize == 60 * kMb);
  assert(snapshot.bytes == 72 * kMb);

  // Free and reuse the quota.
  registry.Account(index, -static_cast<int64_t>(72 * kMb));
  assert(registry.Snapshot(index, &snapshot));
  assert(snapshot.bytes == 0);
  assert(snapshot.peakBytes == 72 * kMb);
  assert(registry.Admit(index, 100 * kMb, &soft));

  // A zero hard limit means unlimited.
  registry.SetLimits(index, 0, 0);
  assert(registry.Admit(index, 1024 * kMb, &soft));
}

void IsolationTest() {
  ps4owner::Registry registry;
  const int first = registry.FindOrCreate("pvr.one");
  const int second = registry.FindOrCreate("script.two");
  assert(first >= 0 && second >= 0 && first != second);
  registry.SetLimits(first, 32 * kMb, 64 * kMb);
  registry.SetLimits(second, 16 * kMb, 32 * kMb);

  registry.Account(first, static_cast<int64_t>(48 * kMb));
  registry.Account(second, static_cast<int64_t>(8 * kMb));

  ps4owner::OwnerState firstState;
  ps4owner::OwnerState secondState;
  assert(registry.Snapshot(first, &firstState));
  assert(registry.Snapshot(second, &secondState));
  assert(firstState.bytes == 48 * kMb);
  assert(secondState.bytes == 8 * kMb);

  // The first owner is under its hard limit; the second is not the one
  // being charged by the first owner's allocation.
  int soft = 0;
  assert(registry.Admit(first, 8 * kMb, &soft));
  assert(registry.Admit(second, 8 * kMb, &soft));
  assert(!registry.Admit(second, 32 * kMb, &soft));
}

void LimitsTest() {
  const std::vector<ps4owner::LimitEntry> entries = {
      {"default_soft_mb", 32},
      {"default_hard_mb", 64},
      {"pvr.soft_mb", 80},
      {"pvr.hard_mb", 128},
      {"pvr.iptvsimple.soft_mb", 100},
      {"game.hard_mb", 256},
  };

  uint64_t soft = 0;
  uint64_t hard = 0;

  // Exact soft, prefix hard.
  ps4owner::ResolveOwnerLimits("pvr.iptvsimple", entries, &soft, &hard);
  assert(soft == 100 * kMb);
  assert(hard == 128 * kMb);

  // Prefix soft and hard.
  ps4owner::ResolveOwnerLimits("pvr.other", entries, &soft, &hard);
  assert(soft == 80 * kMb);
  assert(hard == 128 * kMb);

  // Default soft, default hard.
  ps4owner::ResolveOwnerLimits("script.test", entries, &soft, &hard);
  assert(soft == 32 * kMb);
  assert(hard == 64 * kMb);

  // Prefix hard, default soft: the two fields are independent.
  ps4owner::ResolveOwnerLimits("game.libretro", entries, &soft, &hard);
  assert(soft == 32 * kMb);
  assert(hard == 256 * kMb);

  // Values are clamped and hard never ends below soft.
  const std::vector<ps4owner::LimitEntry> clamp = {
      {"default_soft_mb", 5000},
      {"default_hard_mb", 10},
  };
  ps4owner::ResolveOwnerLimits("script.test", clamp, &soft, &hard);
  assert(soft == 2048 * kMb);
  assert(hard == 2048 * kMb);

  // No file: generic type default.
  ps4owner::ResolveOwnerLimits("pvr.iptvsimple", {}, &soft, &hard);
  assert(soft == 96 * kMb);
  assert(hard == 160 * kMb);
}

void TableLimitTest() {
  ps4owner::Registry registry;
  char id[32];
  for (size_t i = 0; i < ps4owner::kMaxOwners; ++i) {
    std::snprintf(id, sizeof(id), "addon.%zu", i);
    assert(registry.FindOrCreate(id) >= 0);
  }
  assert(registry.FindOrCreate("addon.overflow") == -1);
  assert(registry.Count() == ps4owner::kMaxOwners);
}

} // namespace

int main() {
  LifecycleTest();
  QuotaTest();
  IsolationTest();
  LimitsTest();
  TableLimitTest();
  std::printf("owner-registry host test: PASS\n");
  return 0;
}
