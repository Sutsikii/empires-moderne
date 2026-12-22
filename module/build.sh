#!/bin/sh
# Compile d3d8.dll (Windows 32 bits). Demande mingw-w64 : apt install gcc-mingw-w64-i686
set -e
cd "$(dirname "$0")"
i686-w64-mingw32-gcc -O2 -D_WIN32_WINNT=0x0600 -Wall -Wextra -shared -static-libgcc -s \
  -o d3d8.dll sansbord.c potes.c regles.c langue.c d3d8.def -Wl,--enable-stdcall-fixup -luser32 -lgdi32 -lws2_32
