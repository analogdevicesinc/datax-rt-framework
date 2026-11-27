#!/usr/bin/env python3
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause
"""Show e8_camera's preview frames with the detected boxes drawn on them.

Receives both UDP streams of the example:
  frames, port 5014      whole rows per datagram, led by frame number, first row, width, height;
                         an RGB frame as three planes, R, G, B (the header's height is 3x the frame's)
  detections, port 5015  one datagram per frame: frame number, count, then slots of
                         x1, y1, x2, y2, score (per mille), the first count of them used
The detections numbered N belong to frame N and arrive after it, so a frame is shown once its
detections are in, or after --wait seconds without them. The frame size comes from the datagrams
(the board may send a scaled-down preview); the boxes are in --det-size pixels and are scaled to
it. The window shows the frame at --det-size unless --zoom says otherwise.

White balance: point the camera at something white or grey (a sheet of paper) filling the centre
of the frame and press w.

Needs numpy and OpenCV:
    pip install numpy opencv-python
"""

import argparse
import collections
import select
import socket
import struct
import sys
import time

import cv2
import numpy as np

HEADER = struct.Struct("<4H")
DET_HEADER = struct.Struct("<2H")
BOX = struct.Struct("<5H")
# A frame this far behind the current one is late; further back, the board restarted
LATE_FRAMES = 8
# Frames kept waiting for their detections
MAX_PENDING = 4
# Window the frame rates are measured over, seconds
FPS_WINDOW = 2.0
# White balance: the centre part of the frame measured, and the pixel values left out as clipped
# (a channel at the top saturates, at the bottom it's noise)
WB_REGION = 0.5
WB_LOW, WB_HIGH = 8, 247
# Seconds the measured region stays outlined after w
WB_SHOW = 2.0


def open_socket(port, buffer_bytes):
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, buffer_bytes)
    sock.bind(("0.0.0.0", port))
    sock.setblocking(False)
    return sock


def parse_detections(pkt):
    """(frame number, [(x1, y1, x2, y2, score), ...]) or None"""
    if len(pkt) < DET_HEADER.size:
        return None
    frame, count = DET_HEADER.unpack_from(pkt)
    count = min(count, (len(pkt) - DET_HEADER.size) // BOX.size)
    boxes = [BOX.unpack_from(pkt, DET_HEADER.size + i * BOX.size) for i in range(count)]
    return frame, boxes


def to_bgr(frame, width, height, planes):
    if planes == 1:
        grey = np.frombuffer(bytes(frame), np.uint8).reshape(height, width)
        return cv2.cvtColor(grey, cv2.COLOR_GRAY2BGR)
    r, g, b = np.frombuffer(bytes(frame), np.uint8).reshape(3, height, width)
    return np.dstack((b, g, r))


def draw(image, boxes, scale):
    for x1, y1, x2, y2, score in boxes:
        x1, y1, x2, y2 = (round(v * scale) for v in (x1, y1, x2, y2))
        cv2.rectangle(image, (x1, y1), (x2, y2), (0, 255, 0), 2)
        label = f"person {score / 10:.0f}%"
        cv2.putText(
            image,
            label,
            (x1 + 2, max(y1 - 4, 12)),
            cv2.FONT_HERSHEY_SIMPLEX,
            0.5,
            (0, 255, 0),
            1,
            cv2.LINE_AA,
        )
    return image


def wb_region(image):
    """(x0, y0, x1, y1) of the centre WB_REGION of the image"""
    h, w = image.shape[:2]
    mx, my = int(w * (1 - WB_REGION) / 2), int(h * (1 - WB_REGION) / 2)
    return mx, my, w - mx, h - my


def white_balance(image, gain_r, gain_b):
    """Mean R, G, B of the frame's centre and the gain_r, gain_b that make it neutral, or None"""
    x0, y0, x1, y1 = wb_region(image)
    pixels = image[y0:y1, x0:x1].reshape(-1, 3).astype(np.float64)
    usable = np.all((pixels > WB_LOW) & (pixels < WB_HIGH), axis=1)
    if usable.sum() < 100:
        return None
    b, g, r = pixels[usable].mean(axis=0)
    if r <= 0 or b <= 0:
        return None
    # The preview is already scaled by the running gains: scale them by the ratio left over
    return (r, g, b), gain_r * g / r, gain_b * g / b, usable.mean()


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--frame-port", type=int, default=5014)
    ap.add_argument("--det-port", type=int, default=5015)
    ap.add_argument(
        "--det-size",
        default="648x486",
        help="frame size the boxes are in, WIDTHxHEIGHT",
    )
    ap.add_argument(
        "--grey", action="store_true", help="grey frames instead of RGB planes"
    )
    ap.add_argument(
        "--wait",
        type=float,
        default=0.5,
        help="seconds a frame waits for its detections",
    )
    ap.add_argument(
        "--zoom", type=float, help="window scale (default: show at --det-size)"
    )
    ap.add_argument(
        "--gain-r",
        type=float,
        default=1.0,
        help="the Bin node's gain_r the board runs with, for w",
    )
    ap.add_argument(
        "--gain-b",
        type=float,
        default=1.0,
        help="the Bin node's gain_b the board runs with, for w",
    )
    args = ap.parse_args()
    det_width = int(args.det_size.split("x")[0])
    planes = 1 if args.grey else 3

    frames_sock = open_socket(args.frame_port, 8 << 20)
    dets_sock = open_socket(args.det_port, 1 << 20)
    print(
        f"frames on udp :{args.frame_port}, detections on udp :{args.det_port}",
        file=sys.stderr,
    )

    # From the first datagram
    width = height = header_size = frame = None
    current = None
    pending = []  # (frame number, BGR image, completion time), oldest first
    detections = {}  # frame number -> boxes

    # (arrival time, frame number) of the frames shown in the last FPS_WINDOW seconds
    recent = collections.deque()

    def rates(number):
        """Frames shown per second, and frames the board sent per second (from the numbers)"""
        now = time.monotonic()
        recent.append((now, number))
        while now - recent[0][0] > FPS_WINDOW:
            recent.popleft()
        if len(recent) < 2:
            return None, None
        span = recent[-1][0] - recent[0][0]
        if span <= 0:
            return None, None
        sent = (recent[-1][1] - recent[0][1]) & 0xFFFF
        return (len(recent) - 1) / span, sent / span

    # The last frame shown, as received (no boxes or text), for w; and when w was pressed
    last = {"image": None, "wb_time": None}

    def show(number, image):
        last["image"] = image.copy()
        zoom = args.zoom if args.zoom else det_width / image.shape[1]
        if zoom != 1.0:
            image = cv2.resize(
                image, None, fx=zoom, fy=zoom, interpolation=cv2.INTER_LINEAR
            )
        boxes = detections.pop(number, None)
        draw(image, boxes if boxes is not None else [], image.shape[1] / det_width)
        tag = f"frame {number}, {len(boxes) if boxes is not None else '?'} person(s)"
        cv2.putText(
            image,
            tag,
            (6, image.shape[0] - 8),
            cv2.FONT_HERSHEY_SIMPLEX,
            0.5,
            (255, 255, 255),
            1,
            cv2.LINE_AA,
        )
        shown_fps, board_fps = rates(number)
        if shown_fps is not None:
            # Board: frames it numbered, received or not; shown: frames that made it here
            text = f"{shown_fps:4.1f} fps shown, {board_fps:4.1f} fps board"
            (w, h), _ = cv2.getTextSize(text, cv2.FONT_HERSHEY_SIMPLEX, 0.6, 1)
            cv2.rectangle(image, (0, 0), (w + 12, h + 12), (0, 0, 0), -1)
            cv2.putText(
                image,
                text,
                (6, h + 6),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.6,
                (0, 255, 255),
                1,
                cv2.LINE_AA,
            )
        if last["wb_time"] is not None and time.monotonic() - last["wb_time"] < WB_SHOW:
            x0, y0, x1, y1 = wb_region(image)
            cv2.rectangle(image, (x0, y0), (x1, y1), (255, 255, 255), 1)
        cv2.imshow("e8_camera", image)

    def report_white_balance():
        if last["image"] is None:
            print("white balance: no frame yet", file=sys.stderr)
            return
        last["wb_time"] = time.monotonic()
        result = white_balance(last["image"], args.gain_r, args.gain_b)
        if result is None:
            print(
                "white balance: the centre is too dark or clipped; point the camera at "
                "something white or grey, not too bright",
                file=sys.stderr,
            )
            return
        (r, g, b), gain_r, gain_b, used = result
        print(
            f"white balance: centre mean R {r:.0f}, G {g:.0f}, B {b:.0f} "
            f"({used:.0%} of its pixels used) -> gain_r {gain_r:.2f}, gain_b {gain_b:.2f} "
            "(gain_g 1.0)",
            file=sys.stderr,
        )

    while True:
        readable, _, _ = select.select([frames_sock, dets_sock], [], [], 0.01)

        if dets_sock in readable:
            while True:
                try:
                    pkt = dets_sock.recv(2048)
                except BlockingIOError:
                    break
                parsed = parse_detections(pkt)
                if parsed is not None:
                    detections[parsed[0]] = parsed[1]
            # Bounded: drop numbers no frame will ask for
            if len(detections) > 64:
                for key in sorted(detections)[:-32]:
                    del detections[key]

        if frames_sock in readable:
            while True:
                try:
                    pkt = frames_sock.recv(65536)
                except BlockingIOError:
                    break
                if len(pkt) < HEADER.size:
                    continue
                number, row, *size = HEADER.unpack_from(pkt)
                data = pkt[HEADER.size :]
                if tuple(size) != header_size and size[0] and size[1] % planes == 0:
                    # The first frame, or the board now sends another size
                    header_size = tuple(size)
                    width, height = size[0], size[1] // planes
                    frame = bytearray(width * height * planes)
                    current = None
                    print(f"frames of {width}x{height}", file=sys.stderr)
                if (
                    tuple(size) != header_size
                    or len(data) % width
                    or row + len(data) // width > header_size[1]
                ):
                    continue
                if number != current:
                    if (
                        current is not None
                        and 0 < (current - number) & 0xFFFF <= LATE_FRAMES
                    ):
                        continue
                    if current is not None:
                        pending.append(
                            (
                                current,
                                to_bgr(frame, width, height, planes),
                                time.monotonic(),
                            )
                        )
                    current = number
                frame[row * width : row * width + len(data)] = data

        # Show frames whose detections are in, or that waited long enough
        now = time.monotonic()
        while pending and (
            pending[0][0] in detections
            or now - pending[0][2] >= args.wait
            or len(pending) > MAX_PENDING
        ):
            number, image, _ = pending.pop(0)
            show(number, image)

        key = cv2.waitKey(1) & 0xFF
        if key in (ord("q"), 27):
            break
        if key == ord("w"):
            report_white_balance()

    cv2.destroyAllWindows()


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
