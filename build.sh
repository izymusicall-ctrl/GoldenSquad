#!/bin/sh

# clang++ -I src\externals\win32\raylib-6.2_win64_mingw-w64\include -lgdi32 -lwinmm src\externals\win32\raylib-6.2_win64_mingw-w64\lib\libraylib.a src\main.cpp

set -eu
cd "$(dirname "$0")"

raylib=src/externals/linux/raylib-6.2_linux_amd64
mkdir -p build

"${CC:-cc}" -std=c11 -Wall -Wextra -Wpedantic -Werror -g \
    -isystem "$raylib/include" -isystem src/externals \
    src/main.c src/platforms/Linux/linuxos.c "$raylib/lib/libraylib.a" \
    -lX11 -lGL -lopenal -lm -pthread -ldl -o build/goldensquad

cp assets/fonts/Iosevka-Regular.ttf assets/fonts/Iosevka-LICENSE.md \
    assets/images/canyon.png build/

printf 'Built %s/build/goldensquad\n' "$PWD"
