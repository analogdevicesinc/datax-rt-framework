#!/bin/bash
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause
#
# Stream the HE or HP core RTT console through the onboard J-Link.
# usage: rtt-view.sh <build dir>
set -euo pipefail

B=${1:?usage: rtt-view.sh <build dir>}
NM=$(grep ^CMAKE_NM: "$B/CMakeCache.txt" | cut -d= -f2)
case $(grep ^DXRT_TARGET: "$B/CMakeCache.txt" | cut -d= -f2) in
    */rtss_hp) CORE=M55_HP ;;
    */rtss_he) CORE=M55_HE ;;
    *) echo "$B is not an HE or HP build" >&2; exit 1 ;;
esac
ADDR=0x$("$NM" "$B/zephyr/zephyr.elf" | awk '/ _SEGGER_RTT$/ {print $1}')
echo "RTT block at $ADDR"
CMDS=$(mktemp)
printf 'connect\nexec SetRTTAddr %s\nsleep 100000000\n' "$ADDR" > "$CMDS"
JLinkExe -NoGui 1 -Device AE822FA0E5597LS0_$CORE -If SWD -Speed 4000 -AutoConnect 1 \
         -RTTTelnetPort 19021 -CommandFile "$CMDS" > /dev/null &
trap 'kill $!; rm -f "$CMDS"' EXIT
sleep 2
JLinkRTTClient
