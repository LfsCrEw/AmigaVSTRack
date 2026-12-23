#!/bin/sh
# Compila i tre eseguibili. Uso: ./compila.sh <cartella di llvm-mingw>   (https://github.com/mstorsjo/llvm-mingw)
set -eu
L="$1/bin"; cd "$(dirname "$0")"; mkdir -p binari
una() {  # $1 = compilatore, $2 = nome nostro
    o=$(mktemp -d)
    "$L/$1-w64-mingw32-windres" -I risorse risorse/bridge.rc -O coff -o "$o/r.o"
    "$L/$1-w64-mingw32-clang++" -std=c++17 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0601 -DWINVER=0x0601 -DNOMINMAX -DWIN32_LEAN_AND_MEAN \
        Sorgenti/*.cpp "$o/r.o" -o "binari/AmigaVSTBridge_$2.exe" -static -municode -mwindows -s \
        -lws2_32 -liphlpapi -lwinmm -lgdi32 -luser32 -lshell32 -lole32 -luuid -lwindowscodecs -lversion -ladvapi32
    rm -rf "$o"; echo "fatto: binari/AmigaVSTBridge_$2.exe"
}
rm -f binari/AmigaVSTBridge_*.exe
una i686 x86 & a=$!; una x86_64 x64 & b=$!; una aarch64 ARM64 & c=$!
wait $a; wait $b; wait $c
ls -l binari
