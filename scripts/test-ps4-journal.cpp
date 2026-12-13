/* Host test for PS4JournalCore.h: entry formatting and segment policy.
 * Build: g++ -I port/overlay/xbmc/platform/ps4 scripts/test-ps4-journal.cpp
 */
#include "PS4JournalCore.h"

#include <cstdio>
#include <cstring>

static int failures = 0;

#define CHECK(cond, what)                                                     \
  do                                                                          \
  {                                                                           \
    if (!(cond))                                                              \
    {                                                                         \
      std::fprintf(stderr, "FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__);   \
      ++failures;                                                             \
    }                                                                         \
  } while (0)

int main()
{
  char buf[ps4journal::kMaxLineBytes + 64];

  /* Normal entry: fields in order, single trailing newline. */
  int n = ps4journal::FormatEntry(buf, sizeof(buf), 1797187347000ULL, 12345, "abc123", 6,
                                  "general", 0x7ed91ULL, 42, "hello world", 11);
  CHECK(n > 0, "format basic returns length");
  CHECK(std::strstr(buf, "ts=1797187347000 ") != nullptr, "ts field");
  CHECK(std::strstr(buf, "up=12345 ") != nullptr, "up field");
  CHECK(std::strstr(buf, "boot=abc123 ") != nullptr, "boot field");
  CHECK(std::strstr(buf, "prio=6 ") != nullptr, "prio field");
  CHECK(std::strstr(buf, "unit=general ") != nullptr, "unit field");
  CHECK(std::strstr(buf, "tid=7ed91 ") != nullptr, "tid field");
  CHECK(std::strstr(buf, "seq=42 ") != nullptr, "seq field");
  CHECK(std::strstr(buf, " hello world\n") != nullptr, "message and newline");
  CHECK(buf[n] == '\0', "nul terminated at returned length");

  /* Message newlines/carriage returns become spaces: one line per entry. */
  n = ps4journal::FormatEntry(buf, sizeof(buf), 1, 2, "b", 4, "u", 3, 4, "a\nb\rc", 5);
  CHECK(n > 0 && std::strchr(buf, '\n') == buf + n - 1, "embedded newlines sanitized");
  CHECK(std::strstr(buf, " a b c\n") != nullptr, "sanitized message text");

  /* Unit token sanitized: spaces and slashes become underscores. */
  n = ps4journal::FormatEntry(buf, sizeof(buf), 1, 2, "b", 6, "pvr iptv/simple", 3, 4, "x", 1);
  CHECK(n > 0 && std::strstr(buf, "unit=pvr_iptv_simple ") != nullptr, "unit sanitized");

  /* Priority clamped to the syslog 0..7 range. */
  n = ps4journal::FormatEntry(buf, sizeof(buf), 1, 2, "b", 99, "u", 3, 4, "x", 1);
  CHECK(n > 0 && std::strstr(buf, "prio=7 ") != nullptr, "prio clamped high");
  n = ps4journal::FormatEntry(buf, sizeof(buf), 1, 2, "b", -5, "u", 3, 4, "x", 1);
  CHECK(n > 0 && std::strstr(buf, "prio=0 ") != nullptr, "prio clamped low");

  /* Oversized message truncated to the line bound, never past the buffer. */
  static char big[8192];
  std::memset(big, 'y', sizeof(big));
  n = ps4journal::FormatEntry(buf, sizeof(buf), 1, 2, "b", 6, "u", 3, 4, big, sizeof(big));
  CHECK(n > 0 && static_cast<size_t>(n) <= ps4journal::kMaxLineBytes, "line bound respected");
  CHECK(buf[n] == '\0' && buf[n - 1] == '\n', "truncated line still ends with newline");

  /* Tiny buffer is rejected instead of overflowing. */
  char tiny[16];
  n = ps4journal::FormatEntry(tiny, sizeof(tiny), 1, 2, "b", 6, "u", 3, 4, "x", 1);
  CHECK(n < 0, "tiny buffer rejected");

  /* Null arguments are rejected. */
  CHECK(ps4journal::FormatEntry(nullptr, 10, 1, 2, "b", 6, "u", 3, 4, "x", 1) < 0,
        "null out rejected");
  CHECK(ps4journal::FormatEntry(buf, sizeof(buf), 1, 2, nullptr, 6, "u", 3, 4, "x", 1) < 0,
        "null boot rejected");

  /* Segment rotation policy: rotate at the size cap, keep slots bounded. */
  CHECK(!ps4journal::ShouldRotate(0, 100), "no rotate on empty segment");
  CHECK(ps4journal::ShouldRotate(ps4journal::kSegmentBytes, 10), "rotate at cap");
  CHECK(ps4journal::ShouldRotate(ps4journal::kSegmentBytes - 50, 100),
        "rotate when next line crosses cap");
  CHECK(!ps4journal::ShouldRotate(ps4journal::kSegmentBytes - 200, 100),
        "no rotate when next line fits");
  CHECK(ps4journal::NextSegment(7) == 0, "segment index wraps within slots");
  CHECK(ps4journal::NextSegment(0) == 1, "segment index advances");

  char name[64];
  int m = ps4journal::SegmentName(3, name, sizeof(name));
  CHECK(m > 0 && std::strcmp(name, "journal.000003.log") == 0, "segment name format");
  for (int slot = 0; slot < ps4journal::kMaxSegments; ++slot)
  {
    m = ps4journal::SegmentName(slot, name, sizeof(name));
    CHECK(m > 0, "segment name for every slot");
  }

  if (failures == 0)
    std::printf("test-ps4-journal: PASS\n");
  return failures == 0 ? 0 : 1;
}
