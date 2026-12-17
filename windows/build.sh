#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${MINGW_BIN:?Set MINGW_BIN to an llvm-mingw bin directory}"
output="${1:-./PocketChess.exe}"
obj=$(mktemp -d);trap 'rm -rf "$obj"' EXIT
"$MINGW_BIN/x86_64-w64-mingw32-clang" -O2 -c thirdparty/puff.c -o "$obj/puff.o"
"$MINGW_BIN/x86_64-w64-mingw32-windres" pieces.rc -O coff -o "$obj/pieces.res"
"$MINGW_BIN/x86_64-w64-mingw32-clang++" -std=c++17 -O2 -DNDEBUG -march=core2 -static -municode -mwindows -s ../chess.cpp ../engine.cpp app.cpp uci.cpp download.cpp "$obj/puff.o" "$obj/pieces.res" -lgdi32 -lmsimg32 -lcomdlg32 -lshell32 -lole32 -lwinhttp -lbcrypt -luuid -lcomctl32 -o "$output"
