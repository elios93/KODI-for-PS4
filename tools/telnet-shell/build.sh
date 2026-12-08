#!/usr/bin/env bash
#
# Build the native Telnet Shell as a PS4 user app (sceNet listener, no
# fork/pipe/dup).  Output: tools/telnet-shell/build/telnet-shell-native.pkg
#
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
TC="${OO_PS4_TOOLCHAIN:-${PS4SDK:-$HOME/ps4sdk/OpenOrbis/PS4Toolchain}}"
BUILD="$ROOT/build"
PKGTOOL="$TC/bin/linux/PkgTool.Core"
CREATE_FSELF="$TC/bin/linux/create-fself"

[[ -d "$TC/include" ]] || { echo "PS4 SDK not found at $TC" >&2; exit 1; }
[[ -x "$PKGTOOL" ]] || { echo "PkgTool.Core not found" >&2; exit 1; }
[[ -x "$CREATE_FSELF" ]] || { echo "create-fself not found" >&2; exit 1; }

rm -rf "$BUILD"
mkdir -p "$BUILD/obj"

CFLAGS=(
  --target=x86_64-pc-freebsd12-elf
  -fPIC -funwind-tables -fdata-sections -ffunction-sections
  -nostdinc -isysroot "$TC"
  -isystem "$TC/include" -isystem "$TC/include/c++/v1"
  -I"$ROOT"
  -D__ORBIS__ -DPS4_NO_KEXEC -DTITLE_ID='"BREW00009"'
  -O2 -g -Wall
)

for src in "$ROOT"/commands/*.c; do
  obj="$BUILD/obj/$(basename "${src%.c}").o"
  clang "${CFLAGS[@]}" -c "$src" -o "$obj"
done

for src in main_server.c shell.c sys_orbis.c kern_orbis.c netio.c; do
  obj="$BUILD/obj/${src%.c}.o"
  clang "${CFLAGS[@]}" -c "$ROOT/$src" -o "$obj"
done

ld.lld -o "$BUILD/daemon.elf" -m elf_x86_64 -pie --eh-frame-hdr \
  --script "$TC/link.x" \
  "$TC/lib/crt1.o" "$TC/lib/crti.o" \
  -L"$TC/lib" "$BUILD"/obj/*.o \
  -lkernel -lc -lSceNet -lSceSysmodule \
  "$TC/lib/crtn.o"

"$CREATE_FSELF" -in="$BUILD/daemon.elf" -eboot="$BUILD/daemon.bin"

cp "$TC/src/modules/libc.prx" "$BUILD/libc.prx"
cp "$TC/src/modules/libSceFios2.prx" "$BUILD/libSceFios2.prx"

convert -size 512x512 xc:'#101820' \
  -fill '#4cc2ff' -gravity center -pointsize 44 \
  -annotate 0 'TELNET\nSHELL' "$BUILD/icon0.png"

export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1
export LD_LIBRARY_PATH="$REPO/tools/ssl-compat${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

"$PKGTOOL" sfo_new "$BUILD/install.sfo"
"$PKGTOOL" sfo_setentry "$BUILD/install.sfo" APP_TYPE --type Integer --maxsize 4 --value 1
"$PKGTOOL" sfo_setentry "$BUILD/install.sfo" APP_VER --type Utf8 --maxsize 8 --value '01.03'
"$PKGTOOL" sfo_setentry "$BUILD/install.sfo" ATTRIBUTE --type Integer --maxsize 4 --value 0
"$PKGTOOL" sfo_setentry "$BUILD/install.sfo" CATEGORY --type Utf8 --maxsize 4 --value 'gd'
"$PKGTOOL" sfo_setentry "$BUILD/install.sfo" CONTENT_ID --type Utf8 --maxsize 48 --value 'IV0000-BREW00009_00-TELNETSHELL00000'
"$PKGTOOL" sfo_setentry "$BUILD/install.sfo" DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
"$PKGTOOL" sfo_setentry "$BUILD/install.sfo" SYSTEM_VER --type Integer --maxsize 4 --value 0
"$PKGTOOL" sfo_setentry "$BUILD/install.sfo" TITLE --type Utf8 --maxsize 128 --value 'Telnet Shell'
"$PKGTOOL" sfo_setentry "$BUILD/install.sfo" TITLE_ID --type Utf8 --maxsize 12 --value 'BREW00009'
"$PKGTOOL" sfo_setentry "$BUILD/install.sfo" VERSION --type Utf8 --maxsize 8 --value '01.03'

cat > "$BUILD/user_app.gp4" <<'GP4'
<?xml version="1.0"?>
<psproject xmlns:xsd="http://www.w3.org/2001/XMLSchema"
           xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"
           fmt="gp4" version="1000">
  <volume>
    <volume_type>pkg_ps4_app</volume_type>
    <volume_ts>2026-12-04 00:00:00</volume_ts>
    <package content_id="IV0000-BREW00009_00-TELNETSHELL00000"
             passcode="00000000000000000000000000000000"
             storage_type="digital50" app_type="full" />
    <chunk_info chunk_count="1" scenario_count="1">
      <chunks><chunk id="0" layer_no="0" label="Chunk #0" /></chunks>
      <scenarios default_id="0">
        <scenario id="0" type="sp" initial_chunk_count="1" label="Scenario #0">0</scenario>
      </scenarios>
    </chunk_info>
  </volume>
  <files img_no="0">
    <file orig_path="daemon.bin"      targ_path="eboot.bin"/>
    <file orig_path="install.sfo"     targ_path="sce_sys/param.sfo"/>
    <file orig_path="icon0.png"       targ_path="sce_sys/icon0.png"/>
    <file orig_path="libc.prx"        targ_path="sce_module/libc.prx"/>
    <file orig_path="libSceFios2.prx" targ_path="sce_module/libSceFios2.prx"/>
  </files>
  <rootdir>
    <dir targ_name="sce_module"/>
    <dir targ_name="sce_sys"/>
  </rootdir>
</psproject>
GP4

(
  cd "$BUILD"
  "$PKGTOOL" pkg_build user_app.gp4 .
  "$PKGTOOL" pkg_validate "IV0000-BREW00009_00-TELNETSHELL00000.pkg"
)

cp "$BUILD/IV0000-BREW00009_00-TELNETSHELL00000.pkg" "$ROOT/telnet-shell-native.pkg"
sha256sum "$ROOT/telnet-shell-native.pkg"
ls -l "$ROOT/telnet-shell-native.pkg" "$BUILD/daemon.bin" "$BUILD/daemon.elf"
