#!/bin/bash
# Build AisleRiot.exe for 64-bit and 32-bit Windows with MSYS2's MSVCRT
# MinGW toolchains (so it runs on Windows 7 and later), then the installer.
#
# Usage, from any MSYS2 shell:  ./build.sh [x64|x86|all|installer]   (default: all)
set -eu
cd "$(dirname "$0")"
what="${1:-all}"

build_arch() {
  local arch="$1" prefix target
  if [ "$arch" = x64 ]; then prefix=/c/msys64/mingw64; target=pe-x86-64; else prefix=/c/msys64/mingw32; target=pe-i386; fi
  local out="build/$arch"
  mkdir -p "$out"
  local rcflags=""
  [ -f res/app.ico ] && rcflags="-DHAVE_ICON"
  PATH="$prefix/bin:$PATH"
  windres $rcflags -F "$target" -I res -O coff res/app.rc -o "$out/app.res.o"
  g++ -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter \
    -municode -mwindows -static -s \
    -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0601 -DWINVER=0x0601 \
    src/*.cpp "$out/app.res.o" -o "$out/AisleRiot.exe" \
    -lgdiplus -lcomctl32 -lshell32 -lole32 -luuid -ladvapi32 -luser32 -lgdi32
  echo "built $out/AisleRiot.exe"
}

case "$what" in
  x64|x86) build_arch "$what" ;;
  all) build_arch x64; build_arch x86 ;;
  installer) ;;
  *) echo "usage: $0 [x64|x86|all|installer]" >&2; exit 2 ;;
esac

if [ "$what" = all ] || [ "$what" = installer ]; then
  /c/msys64/mingw64/bin/makensis -V2 installer/aisleriot.nsi
  echo "built build/AisleRiot-Setup-1.0.1.exe"
fi
