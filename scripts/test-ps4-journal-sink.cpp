/* Host test for the runtime journal sink (PS4Journal.h): writes enough
 * entries to rotate through every segment slot, then the reader test in
 * scripts/test-ps4-journal.py checks the ring and the filters.
 *
 * Usage: test-ps4-journal-sink <journal-dir>
 */

#include "PS4Journal.h"

#include <cstdio>

int main(int argc, char** argv)
{
  if (argc > 1)
    ps4journal::SetDirectory(argv[1]);
  ps4journal::Init();
  if (ps4journal::Level() <= 0)
  {
    std::fprintf(stderr, "sink test: journal disabled\n");
    return 1;
  }

  /* ~590-byte entries (the message is bounded by kMsgBytes): 70000 of
   * them exceed 9 segments of 4 MiB and force the 8-slot ring to wrap,
   * so the oldest entries must be gone. */
  char fill[880];
  for (size_t i = 0; i < sizeof(fill) - 1; ++i)
    fill[i] = static_cast<char>('a' + (i % 26));
  fill[sizeof(fill) - 1] = '\0';

  const int total = 70000;
  for (int i = 0; i < total; ++i)
  {
    const char* unit = (i % 3 == 0) ? "module" : (i % 3 == 1) ? "owner" : "runtime";
    ps4journal::Event(unit, i % 8, "evt=test i=%d fill=%s", i, fill);
  }
  ps4journal::Event("crash", 2, "evt=signal sig=11 rip=%p", reinterpret_cast<void*>(0x1b91065));
  ps4journal::EventSignal("crash", 2, "evt=signal-async sig=11");
  ps4journal::Shutdown();
  std::printf("sink wrote %d entries\n", total + 2);
  return 0;
}
