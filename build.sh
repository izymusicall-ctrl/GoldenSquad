#!/bin/sh
set -eu
cd "$(dirname "$0")"
mode=${1:-release}
case "$mode" in
  debug) set -- -g3 -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=undefined ;;
  release) set -- -O2 -DNDEBUG ;;
  *) printf 'usage: %s [debug|release]\n' "$0" >&2; exit 2 ;;
esac
raylib=src/externals/linux/raylib-6.2_linux_amd64
mkdir -p build/assets/fonts build/assets/images
"${CC:-cc}" -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion "$@" \
  -isystem "$raylib/include" src/main.c src/platforms/linux/linux.c src/update.c src/assets.c src/theme.c \
  src/ui/views.c src/ui/widgets.c "$raylib/lib/libraylib.a" \
  -lX11 -lGL -lopenal -lm -pthread -ldl -o build/goldensquad
cp assets/fonts/Inter-*.ttf assets/fonts/Inter-LICENSE.txt build/assets/fonts/
cp assets/images/*.png build/assets/images/
printf 'Built %s (%s)\n' "$PWD/build/goldensquad" "$mode"
