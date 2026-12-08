// Host regression test for the PS4 sendfile header/trailer guard.
//
// CPython 3.14 leaves hdr_cnt/trl_cnt uninitialized when there are no
// headers/trailers, so the wrapper must ignore the count for a NULL vector.
// The real crash (0.1.4am, SIGSEGV in __wrap_sendfile) is documented in
// docs/sessions/2026-12-06-sendfile-fs01.md.
#include "PS4SendfilePolicy.h"

#include <cstdio>

int main()
{
  int vector = 0;

  if (PS4SendfileVectorCount(nullptr, 0) != 0)
    return 1;
  if (PS4SendfileVectorCount(nullptr, 42) != 0)
    return 2;
  if (PS4SendfileVectorCount(&vector, 3) != 3)
    return 3;
  if (PS4SendfileVectorCount(&vector, 0) != 0)
    return 4;
  if (PS4SendfileVectorCount(&vector, -1) != 0)
    return 5;

  std::printf("sendfile-hdtr: PASS\n");
  return 0;
}
