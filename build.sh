#!/bin/sh
# build.sh: build build/nuclearwar.exe with mingw-w64 (from WSL or MSYS2).
#   ./build.sh                 build everything
#   ./build.sh check FILE...   only compile the given files (syntax and warnings)
#   CONSOLE=1 ./build.sh       console subsystem (test output on stdout)
set -e
cd "$(dirname "$0")"
CC=${CC:-x86_64-w64-mingw32-gcc}
CFLAGS="-std=c17 -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-override-init -Wno-missing-field-initializers -Isrc"
if [ "$1" = check ]; then
    shift
    for f in "$@"; do $CC $CFLAGS -fsyntax-only "$f"; done
    exit 0
fi
SUBSYS=-mwindows
[ -n "$CONSOLE" ] && SUBSYS=-mconsole
mkdir -p build
$CC $CFLAGS $(find src -name '*.c' | sort) -o build/nuclearwar.exe $SUBSYS -lgdi32 -luser32 -lwinmm -lole32
echo "built build/nuclearwar.exe"
