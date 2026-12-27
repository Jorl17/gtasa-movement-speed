#!/bin/sh
# Builds AppRecipes.MovementSpeed.asi and its test. The compilers of llvm-mingw must be in PATH.
set -e
cd "$(dirname "$0")"
i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror -shared -static -s -o AppRecipes.MovementSpeed.asi movement_speed.c
i686-w64-mingw32-clang -O1 -Wall -Wextra -static -o test_movement_speed.exe test_movement_speed.c
