#!/usr/bin/env python3

# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Capture DXRT profiling CTF binary stream from UART to a file."""

import argparse
import signal
import sys
import time
import serial

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port",   help="Serial port (e.g. /dev/ttyUSB0)")
    parser.add_argument("output", help="Output binary file")
    parser.add_argument("-b", "--baud",     type=int, default=115200)
    parser.add_argument("-d", "--duration", type=float, default=None,
                        help="Stop after N seconds (default: Ctrl+C)")
    args = parser.parse_args()

    stop = False
    def _sig(s, f): nonlocal stop; stop = True
    signal.signal(signal.SIGINT,  _sig)
    signal.signal(signal.SIGTERM, _sig)

    deadline = time.monotonic() + args.duration if args.duration else None

    with serial.Serial(args.port, args.baud, timeout=0.1) as ser, \
         open(args.output, "wb") as out:
        total = 0
        t0 = time.monotonic()
        print(f"Capturing {args.port} @ {args.baud} → {args.output}  (Ctrl+C to stop)",
              file=sys.stderr)
        while not stop:
            if deadline and time.monotonic() >= deadline:
                break
            chunk = ser.read(4096)
            if chunk:
                out.write(chunk)
                total += len(chunk)
                elapsed = time.monotonic() - t0
                sys.stderr.write(f"\r{total:,} bytes  {elapsed:.1f}s")
                sys.stderr.flush()

    sys.stderr.write("\n")
    print(f"Captured {total} bytes in {time.monotonic() - t0:.1f}s", file=sys.stderr)


if __name__ == "__main__":
    main()
