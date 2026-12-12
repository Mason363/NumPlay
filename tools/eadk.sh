#!/bin/sh
# customize/ld/eadk.o, NumPlay Studio's start code for an app it installs (customize/install.js), from eadk.s
# Usage: tools/eadk.sh [out.o]
set -e
here="$(cd "$(dirname "$0")/../customize/ld" && pwd)"
arm-none-eabi-as -mcpu=cortex-m7 -mthumb -mfloat-abi=hard -mfpu=fpv5-sp-d16 "$here/eadk.s" -o "${1:-$here/eadk.o}"
