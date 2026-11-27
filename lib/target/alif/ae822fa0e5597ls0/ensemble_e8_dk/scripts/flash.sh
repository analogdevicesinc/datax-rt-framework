#!/bin/bash
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause
#
# Flash the Ensemble E8 cores in one Secure Enclave TOC package. app-write-mram replaces the whole
# TOC, so every core is written each time and a core given no image boots the toolkit's stub.
# usage: flash.sh [--he <bin>] [--hp <bin>] [--xip <bin>@<mram address>]...
#                 [--bl32 <bin> --dtb <dtb> --kernel <xipImage> --rootfs <cramfs-xip>]
#
# The Linux images run in place from MRAM (Alif's XIP layout); the HE/HP images go in the TOC
# package at the MRAM end, so they come out of the rootfs slot. --xip writes any other image
# (e.g. NPU model weights) in place at its MRAM address, for a core to read from there.
#
#   ALIF_SETOOLS_DIR  toolkit dir (exported by dxrt-setup.sh)
#   ALIF_JLINK_SN     J-Link serial number, needed only with more than one probe attached; the
#                     write and reset.sh's reset both go to that probe
set -euo pipefail

usage() {
    cat >&2 <<EOF
usage: $0 [--he <bin>] [--hp <bin>] [--xip <bin>@<mram address>]...
          [--bl32 <bin> --dtb <dtb> --kernel <xipImage> --rootfs <cramfs-xip>]
EOF
    exit 1
}
die() { echo "error: $*" >&2; exit 1; }

HE_SRC=
HP_SRC=
BL32_SRC=
DTB_SRC=
KERNEL_SRC=
ROOTFS_SRC=
XIP_SRCS=()
SETOOLS=${ALIF_SETOOLS_DIR:?not set; source dxrt-setup.sh}
SCRIPTS=$(dirname "$(realpath "$0")")
# The onboard J-Link's VCOM is the SE UART
sn_of() { local s=${1##*J-Link_}; echo $((10#${s%-if00})); }
ports=(/dev/serial/by-id/usb-SEGGER_J-Link_*"${ALIF_JLINK_SN:-}"-if00)
[ -e "${ports[0]}" ] || die "no J-Link VCOM in /dev/serial/by-id (ALIF_JLINK_SN=${ALIF_JLINK_SN:-})"
if [ ${#ports[@]} -gt 1 ]; then
    sns=$(for p in "${ports[@]}"; do printf ' %s' "$(sn_of "$p")"; done)
    die "several J-Links, set ALIF_JLINK_SN to one of:$sns"
fi
ISP_PORT=${ports[0]}
# reset.sh resets the same probe
ALIF_JLINK_SN=$(sn_of "$ISP_PORT")
export ALIF_JLINK_SN

[ $# -gt 0 ] || usage
while [ $# -gt 0 ]; do
    [ $# -ge 2 ] || usage
    case $1 in
        --he) HE_SRC=$2 ;;
        --hp) HP_SRC=$2 ;;
        --bl32) BL32_SRC=$2 ;;
        --dtb) DTB_SRC=$2 ;;
        --kernel) KERNEL_SRC=$2 ;;
        --rootfs) ROOTFS_SRC=$2 ;;
        --xip) XIP_SRCS+=("$2") ;;
        *) usage ;;
    esac
    shift 2
done

LINUX=$BL32_SRC

stage() {
    [ -f "$2" ] || die "$1 image not found: $2"
    cp "$2" "$SETOOLS/build/images/dxrt-$1.bin"
    # MRAM writes need a multiple of 16 bytes; pad before app-gen-toc so the signature covers it
    truncate -s %16 "$SETOOLS/build/images/dxrt-$1.bin"
    echo "dxrt-$1.bin"
}

HE=m55_stub_he.bin
HP=m55_stub_hp.bin
[ -z "$HE_SRC" ] || HE=$(stage he "$HE_SRC")
[ -z "$HP_SRC" ] || HP=$(stage hp "$HP_SRC")
if [ -n "$LINUX" ]; then
    BL32=$(stage bl32 "$BL32_SRC")
    DTB=$(stage dtb "$DTB_SRC")
    KERNEL=$(stage kernel "$KERNEL_SRC")
    ROOTFS=$(stage rootfs "$ROOTFS_SRC")
fi
# {"XIP_<n>": [binary, MRAM address]} for jq
XIPS={}
for i in "${!XIP_SRCS[@]}"; do
    src=${XIP_SRCS[$i]%@*}
    addr=${XIP_SRCS[$i]##*@}
    [ "$addr" != "${XIP_SRCS[$i]}" ] || die "--xip needs <bin>@<mram address>: ${XIP_SRCS[$i]}"
    bin=$(stage "xip$i" "$src")
    XIPS=$(jq --arg k "XIP_$i" --arg bin "$bin" --arg addr "$addr" \
        '. + {($k): [$bin, $addr]}' <<< "$XIPS")
done

# The toolkit's stub TOC with our images in. The Linux images have no "load": they run in place,
# BL32 started by the SE, the rest by BL32 and the kernel.
jq --arg he "$HE" --arg hp "$HP" --arg linux "$LINUX" --arg bl32 "${BL32:-}" \
   --arg dtb "${DTB:-}" --arg kernel "${KERNEL:-}" --arg rootfs "${ROOTFS:-}" \
   --argjson xips "$XIPS" '
    . as $stub
    | def xip($bin; $addr):
        $stub.A32_APP + {binary: $bin, mramAddress: $addr} | del(.loadAddress, .cpu_id, .flags);
    .HE_APP.binary = $he | .HP_APP.binary = $hp
    | if $linux == "" then . else
        {DEVICE} + {
            BOOTLOAD: (xip($bl32; "0x80002000") + {cpu_id: "A32_0", flags: ["boot"]}),
            DTB: xip($dtb; "0x80010000"),
            kernel: xip($kernel; "0x80020000"),
            cramfs: xip($rootfs; "0x80380000")
        } + {HP_APP, HE_APP}
      end
    | . + ($xips | map_values(xip(.[0]; .[1])))' "$SETOOLS/build/config/app-cpu-stubs.json" \
    > "$SETOOLS/build/config/dxrt-toc.json"

echo "Flashing HE=$HE HP=$HP${LINUX:+ + Linux}${XIP_SRCS[*]:+ + XIP ${XIP_SRCS[*]}}"
cd "$SETOOLS"
# Fails on overlapping images, incl. the package (TOC + every "load" image) at the MRAM end
./app-gen-toc -f build/config/dxrt-toc.json

# Once the board has been running, app-write-mram gets "Target did not respond" until a reboot.
# Without -c it prompts for the port, reads EOF and exits 0.
for try in 1 2 3 4; do
    "$SCRIPTS/reset.sh" || echo "warning: J-Link reset failed" >&2
    ./app-write-mram -c "$ISP_PORT" && break
    # app-write-mram prints its errors only on a tty
    [ "$try" -lt 4 ] || die "app-write-mram failed 4 times (SW4 on SE? $ISP_PORT free?)"
done
