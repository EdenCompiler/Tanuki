#!/usr/bin/env sh
# Use an LLVM-MinGW C compiler and the SDL2 MinGW x64 development package.
set -eu
cd "$(dirname "$0")"
sh assets/prepare.sh
: "${WINDOWS_CC:=x86_64-w64-mingw32-clang}"
: "${SDL2_ROOT:?Set SDL2_ROOT to the x86_64-w64-mingw32 SDL2 SDK directory}"
mkdir -p build/windows
"$WINDOWS_CC" -std=c11 -O2 -DLEAF_SYSTEM_SDL -I"$SDL2_ROOT/include/SDL2" \
    Leaf/*.c Tanuki/*.c Leaf-gl/renderer.c Leaf-gl/png.c Leaf-gl/desktop.c \
    -L"$SDL2_ROOT/lib" -lmingw32 -lSDL2main -lSDL2 -lm -mwindows \
    -Wl,--stack,8388608 -o build/windows/tanuki.exe
cp "$SDL2_ROOT/bin/SDL2.dll" build/windows/
