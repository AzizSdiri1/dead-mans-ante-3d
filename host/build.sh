#!/bin/sh
# Test build for PC: host/build/host (fast) and host/build/host_asan (sanitizers)
cd "$(dirname "$0")/.." && mkdir -p host/build
F="-std=gnu2x -Wall -Wextra -Wno-sign-compare -Wno-missing-field-initializers -Wno-format-truncation -Wno-misleading-indentation -Isource -Igen -Wa,-Igen"
S="host/host.c source/rules.c source/gfx.c source/looks.c source/font.c source/net.c gen/data.s"
gcc $F -O2 $S -lm -o host/build/host & gcc $F -g -O1 -fsanitize=address,undefined $S -lm -o host/build/host_asan & wait
