#!/usr/bin/env python3
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause
"""Reassemble UdpFrameSinkNode's UDP stream into raw 8-bit frames on stdout.

Each datagram holds whole rows, led by four little-endian uint16: frame number, first row, width,
height. A frame goes out when the next one starts; rows lost on the way keep the previous frame's
pixels. Datagrams of another size, or with rows outside the frame, are dropped. Play a grey stream
(e8_camera) with:

    view_camera.py | ffplay -f rawvideo -pixel_format gray -video_size 648x486 \\
        -framerate 30 -fflags nobuffer -

An RGB stream (e8_camera) comes as three planes, R, G and B, so its header height is three
times the frame's. --rgb writes them in ffplay's planar order, G, B, R:

    view_camera.py --rgb | ffplay -f rawvideo -pixel_format gbrp -video_size 648x486 \\
        -framerate 30 -fflags nobuffer -
"""

import argparse
import socket
import struct
import sys

HEADER = struct.Struct("<4H")
# A frame this far behind the current one is late; further back, the board restarted
LATE_FRAMES = 8


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument(
        "--bind-address", default="10.0.0.148", help="local IPv4 address to listen on"
    )
    ap.add_argument("--port", type=int, default=5014)
    ap.add_argument("--size", default="648x486", help="frame size, WIDTHxHEIGHT")
    ap.add_argument(
        "--rgb", action="store_true", help="RGB planes in, G, B, R planes (gbrp) out"
    )
    args = ap.parse_args()
    width, height = (int(n) for n in args.size.split("x"))
    planes = 3 if args.rgb else 1
    # As the header gives it: all planes' rows
    size = (width, height * planes)
    plane_bytes = width * height

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4 << 20)
    sock.bind((args.bind_address, args.port))

    out = sys.stdout.buffer
    current, frame = None, bytearray(width * height * planes)

    def write(frame):
        if planes == 3:
            r, g, b = (frame[i * plane_bytes : (i + 1) * plane_bytes] for i in range(3))
            out.write(g + b + r)
        else:
            out.write(frame)
        out.flush()

    while True:
        pkt = sock.recv(65536)
        if len(pkt) < HEADER.size:
            continue
        number, row, *pkt_size = HEADER.unpack_from(pkt)
        data = pkt[HEADER.size :]
        if (
            tuple(pkt_size) != size
            or len(data) % width
            or row + len(data) // width > size[1]
        ):
            continue
        if number != current:
            if current is not None and 0 < (current - number) & 0xFFFF <= LATE_FRAMES:
                continue
            if current is not None:
                write(frame)
            current = number
        frame[row * width : row * width + len(data)] = data


if __name__ == "__main__":
    try:
        main()
    except (BrokenPipeError, KeyboardInterrupt):
        pass
