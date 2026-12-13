#!/usr/bin/env bash
#
# test-sqlite-vfs.sh - host test for the ps4-trace SQLite VFS that
# setup-m1-deps.sh generates (size tracking, WAL shm, process-local locks).
#
# Needs the SQLite amalgamation used by the PS4 build. It is not vendored:
# point PS4_SQLITE_SRC at a sqlite3.c directory or it is looked up in the
# usual build work dirs; without it the test SKIPs.
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${REPO_ROOT}/build/test-sqlite-vfs"
mkdir -p "$OUT_DIR"

find_amalgamation() {
  local candidate
  if [[ -n "${PS4_SQLITE_SRC:-}" ]]; then
    if [[ -f "${PS4_SQLITE_SRC}" ]]; then
      dirname "${PS4_SQLITE_SRC}"
      return 0
    fi
    if [[ -f "${PS4_SQLITE_SRC}/sqlite3.c" ]]; then
      printf '%s\n' "${PS4_SQLITE_SRC}"
      return 0
    fi
  fi
  for candidate in /tmp/sqlite3-ps4-build/sqlite-autoconf-*/sqlite3.c \
                   "${REPO_ROOT}"/build/sqlite-autoconf-*/sqlite3.c; do
    if [[ -f $candidate ]]; then
      dirname "$candidate"
      return 0
    fi
  done
  return 1
}

if ! SQLITE_DIR="$(find_amalgamation)"; then
  echo "SKIP: sqlite3 amalgamation not found (set PS4_SQLITE_SRC to its directory)"
  exit 0
fi

# Extract the VFS C source exactly as the generator would write it.
awk '/cat >"\$work\/ps4_trace_vfs\.c" <<.EOF./{flag=1; next} flag && /^EOF$/{flag=0} flag' \
  "${REPO_ROOT}/scripts/setup-m1-deps.sh" > "${OUT_DIR}/ps4_trace_vfs_gen.c"
[[ -s "${OUT_DIR}/ps4_trace_vfs_gen.c" ]] || { echo "FAIL: empty VFS extraction"; exit 1; }

cc -O1 -Wall -I "${OUT_DIR}" -I "${SQLITE_DIR}" \
  -DSQLITE_THREADSAFE=1 -DSQLITE_ENABLE_DOTFILE_VFS -DSQLITE_MAX_MMAP_SIZE=0 \
  -DSQLITE_OMIT_LOAD_EXTENSION \
  "${REPO_ROOT}/scripts/test-sqlite-vfs.c" "${SQLITE_DIR}/sqlite3.c" \
  -lpthread -lm -ldl -o "${OUT_DIR}/test-sqlite-vfs"

"${OUT_DIR}/test-sqlite-vfs"
