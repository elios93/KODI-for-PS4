#!/usr/bin/env python3
"""Host test for ps4-tls-timeline.py with a synthetic PS4TLS trace."""

import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("tls_timeline",
                                              os.path.join(HERE, "ps4-tls-timeline.py"))
timeline = importlib.util.module_from_spec(spec)
spec.loader.exec_module(timeline)

failures = 0


def check(condition, what):
    global failures
    if not condition:
        print(f"FAIL: {what}", file=sys.stderr)
        failures += 1


LOG = """\
2026-12-14 10:00:00.000 T:1 info <general>: PS4TLS phase=ctx t=1000000 ctx=0x1
2026-12-14 10:00:00.001 T:1 info <general>: PS4TLS phase=handshake-start t=1001000
2026-12-14 10:00:00.002 T:1 info <general>: PS4TLS msg t=1002000 dir=out ct=22 type=1 len=281
2026-12-14 10:00:02.300 T:1 info <general>: PS4TLS msg t=3302000 dir=in ct=22 type=2 len=90
2026-12-14 10:00:02.301 T:1 info <general>: PS4TLS msg t=3303000 dir=in ct=22 type=11 len=3400
2026-12-14 10:00:02.350 T:1 info <general>: PS4TLS msg t=3352000 dir=in ct=22 type=14 len=4
2026-12-14 10:00:02.360 T:1 info <general>: PS4TLS msg t=3362000 dir=out ct=22 type=16 len=66
2026-12-14 10:00:02.400 T:1 info <general>: PS4TLS msg t=3402000 dir=in ct=22 type=20 len=40
2026-12-14 10:00:02.401 T:1 info <general>: PS4TLS phase=handshake-done t=3403000 ver=TLSv1.2 group=X25519 cipher=ECDHE-RSA-AES128-GCM-SHA256 reused=0
2026-12-14 10:00:03.000 T:2 info <general>: PS4TLS phase=ctx t=4000000 ctx=0x2
2026-12-14 10:00:03.001 T:2 info <general>: PS4TLS phase=handshake-start t=4001000
2026-12-14 10:00:03.002 T:2 info <general>: PS4TLS msg t=4002000 dir=out ct=22 type=1 len=281
2026-12-14 10:00:03.122 T:2 info <general>: PS4TLS msg t=4122000 dir=in ct=22 type=2 len=90
2026-12-14 10:00:03.221 T:2 info <general>: PS4TLS phase=handshake-done t=4203000 ver=TLSv1.3 group=X25519 cipher=TLS_AES_128_GCM_SHA256 reused=1
2026-12-14 10:00:03.230 T:2 info <general>: PS4TLS msg t=4230000 dir=in ct=22 type=4 len=193
2026-12-14 10:00:04.000 T:1 info <general>: PS4TLS phase=handshake-start t=5001000
2026-12-14 10:00:04.001 T:1 info <general>: PS4TLS msg t=5002000 dir=out ct=22 type=1 len=281
2026-12-14 10:00:04.002 T:1 info <general>: PS4NET canary phase=post tls=999
"""


def main():
    handshakes = timeline.parse_log(LOG)
    check(len(handshakes) == 3, f"parses three handshake groups (got {len(handshakes)})")

    first = timeline.format_handshake(1, handshakes[0], stall_ms=200)
    text = "\n".join(first)
    check("2402.0 ms" in first[0], "first handshake duration from start to done")
    check("reused=0" in first[0], "done fields reported")
    check("out client_hello" in text and "in server_hello" in text, "message labels")
    check(text.count("<<< STALL") == 1, "only the 2.3 s gap is a stall")
    check("in certificate" in text, "certificate message kept")

    second = timeline.format_handshake(2, handshakes[1], stall_ms=200)
    check("202.0 ms" in second[0], "second handshake duration")
    check("reused=1" in second[0], "session reuse reported")
    check(all("<<< STALL" not in line for line in second), "no stall in the fast handshake")
    check(any("new_session_ticket" in line and "(post)" in line for line in second),
          "post-handshake ticket stays in the finished handshake")

    third = timeline.format_handshake(3, handshakes[2], stall_ms=200)
    check("incomplete" in third[0], "open handshake marked incomplete")

    check(timeline.parse_log("nothing here") == [], "empty log yields no handshakes")

    if failures == 0:
        print("test-ps4-tls-timeline: PASS")
        return 0
    return 1


if __name__ == "__main__":
    sys.exit(main())
