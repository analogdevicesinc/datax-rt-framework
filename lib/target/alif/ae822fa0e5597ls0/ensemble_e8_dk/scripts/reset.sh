#!/bin/bash
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause
#
# Reboot the Ensemble E8 SoC from MRAM: a pulse on the onboard J-Link's nRESET pin. A core's
# SYSRESETREQ (J-Link `r`) only resets that core, so it is no SoC reset.
# usage: reset.sh
#
#   ALIF_JLINK_SN  J-Link serial number, if more than one probe is attached
set -euo pipefail

CMDS=$(mktemp)
trap 'rm -f "$CMDS"' EXIT
printf 'r0\nsleep 20\nr1\nexit\n' > "$CMDS"
timeout 60 JLinkExe -NoGui 1 ${ALIF_JLINK_SN:+-SelectEmuBySN "$ALIF_JLINK_SN"} \
    -CommandFile "$CMDS" > /dev/null
