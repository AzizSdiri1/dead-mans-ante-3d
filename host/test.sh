#!/bin/sh
# Everything at once: rules, screenshots under ASAN, bot runs, input fuzzing. usage: host/test.sh [shot dir]
cd "$(dirname "$0")/.."; O=${1:-host/build/shots}; mkdir -p "$O"; H=host/build
$H/host_asan rules || exit 1
(timeout 100 $H/host_asan shots "$O" 2>&1 | head -20) & (timeout 60 $H/host bot 90 1 2>&1 | tail -3) & (timeout 60 $H/host_asan bot 9 9 2>&1 | tail -12) &
(timeout 60 $H/host_asan fuzz 60000 3 2>&1 | head -20) & (timeout 60 $H/host_asan fuzz 60000 4 2>&1 | head -20) &
(timeout 60 $H/host fuzz 60000 5 verify 2>&1 | head -5) & (timeout 60 $H/host fuzz 60000 6 verify 2>&1 | head -5) & (timeout 60 $H/host bot 9 7 verify 2>&1 | tail -3) & wait
