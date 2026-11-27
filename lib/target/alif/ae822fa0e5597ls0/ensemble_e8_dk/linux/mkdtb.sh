#!/bin/bash
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause
#
# Apply dxrt.dtso (shared memory, UART4 for the HP, USB serial ports) to Alif's prebuilt Linux
# devicetree (APSS-v2.3.0 DevKit TINY or BASE).
# usage: mkdtb.sh <base.dtb> <out.dtb>
set -euo pipefail

[ $# -eq 2 ] || { echo "usage: $0 <base.dtb> <out.dtb>" >&2; exit 1; }

DTBO=$(mktemp --suffix=.dtbo)
trap 'rm -f "$DTBO"' EXIT
# -q: fragments target paths, so dtc can't see the parents' #address-cells and warns
dtc -q -@ -I dts -O dtb -o "$DTBO" "$(dirname "$0")/dxrt.dtso"
fdtoverlay -i "$1" -o "$2" "$DTBO"
