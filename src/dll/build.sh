#!/bin/sh
# Builds the proxy d3dx9_43.dll (i686) with llvm-mingw.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT="$HERE/../.."
CC="$ROOT/tools/llvm-mingw/llvm-mingw-20261117-ucrt-x86_64/bin/i686-w64-mingw32-clang++"
MH="$ROOT/tools/minhook/minhook-1.3.4"
OUT="$ROOT/build"; mkdir -p "$OUT"
"$CC" -std=c++17 -O2 -shared -static -s -Wall -Wno-unused-function \
  -I"$MH/include" -I"$MH/src" \
  "$HERE"/*.cpp "$MH/src/buffer.c" "$MH/src/hook.c" "$MH/src/trampoline.c" "$MH/src/hde/hde32.c" \
  "$HERE/d3dx9_43.def" -o "$OUT/d3dx9_43.dll" -Wl,-Map="$OUT/d3dx9_43.map" -lpsapi -ldbghelp
echo built "$OUT/d3dx9_43.dll"
