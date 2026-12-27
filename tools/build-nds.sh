#!/bin/sh
# Builds the ROM. Uses, in order: a normal devkitPro install, a copy unpacked in ~/.local/share/dkp-root, Docker.
cd "$(dirname "$0")/.."; [ -f gen/data.s ] || python3 tools/assets.py
E="DEVKITPRO=/opt/devkitpro DEVKITARM=/opt/devkitpro/devkitARM PATH=/opt/devkitpro/tools/bin:/opt/devkitpro/devkitARM/bin:$PATH"
L=$HOME/.local/share/dkp-root/opt/devkitpro
if [ -d /opt/devkitpro ]; then exec env $E make "$@"
elif [ -d "$L" ]; then exec bwrap --dev-bind / / --tmpfs /opt --bind "$L" /opt/devkitpro --chdir "$PWD" env $E make "$@"
else exec docker run --rm -v "$PWD":/src -w /src -u "$(id -u):$(id -g)" devkitpro/devkitarm make "$@"; fi
