#!/bin/bash
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause
#
# Repack Alif's prebuilt cramfs-xip rootfs (APSS-v2.3.0 DevKit TINY) with a dxrt program.
# usage: mkrootfs.sh <base.cramfs-xip> <out.cramfs-xip> <program>
#
# <program> goes to /usr/bin (strip it first: XIP stores executables uncompressed, so it costs its
# full size in the ~0.7 MB left in the 2 MiB rootfs slot) and runs from inittab, respawned, its
# output on the console. Removes Alif's hello-world autostart and adds a getty on ttyGS0 (the BASE
# kernel's USB serial gadget; ttyrun skips it if absent).
#
# Needs cramfs-tools (mkcramfs, cramfsck; Alif's pin builds from source) in PATH or in
# CRAMFS_TOOLS_DIR, and fakeroot: the rootfs is owned by root.
set -euo pipefail

[ $# -eq 3 ] || { echo "usage: $0 <base.cramfs-xip> <out.cramfs-xip> <program>" >&2; exit 1; }
if [ -z "${FAKEROOTKEY:-}" ]; then
    exec fakeroot -- "$0" "$@"
fi

BASE=$1
OUT=$2
PROGRAM=$3
PATH=${CRAMFS_TOOLS_DIR:+$CRAMFS_TOOLS_DIR:}$PATH

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
ROOT=$WORK/root

cramfsck -x "$ROOT" "$BASE"
rm -f "$ROOT"/etc/rc?.d/[SK]20helloworld-daemon
echo "ttyGS0::respawn:/usr/sbin/ttyrun ttyGS0 /sbin/getty 115200 ttyGS0" >> "$ROOT/etc/inittab"
install -m 755 "$PROGRAM" "$ROOT/usr/bin/"
echo "::respawn:/usr/bin/$(basename "$PROGRAM")" >> "$ROOT/etc/inittab"

mkcramfs -n alif-tiny-image-devkit-e8 -X "$ROOT" "$OUT"
cramfsck "$OUT"
echo "$OUT: $(stat -c %s "$OUT") bytes"
