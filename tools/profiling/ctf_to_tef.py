#!/usr/bin/env python3

# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Convert DXRT profiling CTF binary stream to Chrome Trace Event Format (TEF)."""

import argparse
import json
import struct
import sys

CTF_TYPE_NAME  = 0
CTF_TYPE_TRACE = 1

NAME_FMT  = "<BB16s"   # type, id, name[16]  — 18 bytes
TRACE_FMT = "<BBII"    # type, id, ts_us, dur_us — 10 bytes
NAME_SIZE  = struct.calcsize(NAME_FMT)
TRACE_SIZE = struct.calcsize(TRACE_FMT)

def host_label(host_id: int) -> str:
    return f"Host {host_id}"


def decode_str(raw: bytes) -> str:
    return raw.split(b"\x00", 1)[0].decode("utf-8", errors="replace")


def convert(data: bytes, scopes_per_host: int = 32) -> list:
    id_to_name: dict[int, str] = {}

    # Per-host data, keyed by host_id.
    host_tid_maps: dict[int, dict[str, int]] = {}
    host_traces: dict[int, list] = {}
    host_heap: dict[int, list] = {}
    host_stack: dict[int, list] = {}

    def get_host(rec_id: int) -> int:
        return rec_id // scopes_per_host

    def get_tid(host_id, name):
        tid_map = host_tid_maps.setdefault(host_id, {})
        if name not in tid_map:
            tid_map[name] = len(tid_map)
        return tid_map[name]

    GAP_THRESHOLD_US = 5_000
    MAX_DUR_US       = 10_000_000   # 10 s — any longer is corrupt
    MAX_TS_JUMP_US   = 60_000_000  # 60 s jump between consecutive records

    last_ts_us: int = 0

    # skip null bytes
    # the first record is a NAME (type=0), so scan
    # for a field that contains a valid string (>= 3 chars).
    pos = 0
    while pos < len(data):
        if pos + NAME_SIZE > len(data):
            break
        if data[pos] != 0:
            pos += 1
            continue
        _, _, raw_name = struct.unpack_from(NAME_FMT, data, pos)
        name_bytes = raw_name.split(b"\x00", 1)[0]
        if len(name_bytes) >= 3 and all(32 <= b < 127 for b in name_bytes):
            break
        pos += 1

    while pos < len(data):
        type_byte = data[pos]

        if type_byte == CTF_TYPE_NAME:
            if pos + NAME_SIZE > len(data):
                break
            _, rec_id, raw_name = struct.unpack_from(NAME_FMT, data, pos)
            id_to_name[rec_id] = decode_str(raw_name)
            pos += NAME_SIZE

        elif type_byte == CTF_TYPE_TRACE:
            if pos + TRACE_SIZE > len(data):
                break
            _, rec_id, ts_us, dur_us = struct.unpack_from(TRACE_FMT, data, pos)
            pos += TRACE_SIZE

            name = id_to_name.get(rec_id)
            if name is None:
                continue
            if dur_us > MAX_DUR_US:
                print(f"Warning: dropped record '{name}' with dur={dur_us} us (corrupt)",
                      file=sys.stderr)
                continue
            if ts_us > last_ts_us + MAX_TS_JUMP_US and last_ts_us > 0:
                print(f"Warning: dropped record '{name}' with ts={ts_us} us "
                      f"(jump {ts_us - last_ts_us} us from {last_ts_us})", file=sys.stderr)
                continue
            last_ts_us = max(last_ts_us, ts_us)
            h = get_host(rec_id)
            if name.startswith("heap["):
                label = name[5:name.index("]")]
                host_heap.setdefault(h, []).append((ts_us, label, dur_us))
            elif name.startswith("stk:"):
                host_stack.setdefault(h, []).append((ts_us, name[4:], dur_us))
            else:
                if dur_us > 0:
                    host_traces.setdefault(h, []).append((ts_us, dur_us, name))

        else:
            print(f"Warning: unknown type byte 0x{type_byte:02x} at offset {pos}, resyncing",
                  file=sys.stderr)
            pos += 1

    all_hosts = sorted(set(
        list(host_traces.keys()) + list(host_heap.keys()) + list(host_stack.keys())
    ))

    # Assign PIDs: 3 per host (trace, heap, stack).
    host_pids: dict[int, tuple[int, int, int]] = {}
    for i, h in enumerate(all_hosts):
        host_pids[h] = (i * 3, i * 3 + 1, i * 3 + 2)

    events = []

    def emit_traces(trace_records, tid_map_for_host, pid_trace):
        by_tid: dict[int, list] = {}
        for ts_start, dur_us, name in trace_records:
            tid = get_tid_from_map(tid_map_for_host, name)
            by_tid.setdefault(tid, []).append((ts_start, dur_us, name))

        for tid, recs in by_tid.items():
            recs.sort(key=lambda r: r[0])
            for i, (ts_start, dur_us, name) in enumerate(recs):
                if i + 1 < len(recs) and ts_start + dur_us > recs[i + 1][0]:
                    continue
                events.append({
                    "ph": "X",
                    "pid": pid_trace,
                    "tid": get_tid_from_map(tid_map_for_host, name),
                    "ts": ts_start,
                    "dur": dur_us,
                    "name": name,
                    "args": {"duration_us": dur_us, "duration_ms": round(dur_us / 1000, 3),
                             "ts_us": ts_start},
                })

        poll_names = [n for n in tid_map_for_host if n == "segment::poll" or n.startswith("poll:")]
        for poll_name in poll_names:
            poll_tid = get_tid_from_map(tid_map_for_host, poll_name)
            polls = sorted([(ts, dur) for ts, dur, n in trace_records if n == poll_name],
                           key=lambda x: x[0])
            for i in range(len(polls) - 1):
                gap_start = polls[i][0] + polls[i][1]
                gap_end   = polls[i + 1][0]
                gap_us    = gap_end - gap_start
                if gap_us >= GAP_THRESHOLD_US:
                    events.append({
                        "ph": "X",
                        "pid": pid_trace,
                        "tid": poll_tid,
                        "ts": gap_start,
                        "dur": gap_us,
                        "name": f"Non-framework CPU time {gap_us/1000:.1f} ms",
                        "cname": "terrible",
                        "args": {"gap_ms": round(gap_us / 1000, 2), "gap_us": gap_us},
                    })

    def get_tid_from_map(tid_map, name):
        if name not in tid_map:
            tid_map[name] = len(tid_map) + 1
        return tid_map[name]

    for h in all_hosts:
        pid_trace, pid_heap, pid_stack = host_pids[h]
        tid_map = host_tid_maps.setdefault(h, {})

        if h in host_traces:
            emit_traces(host_traces[h], tid_map, pid_trace)
        if h in host_heap:
            heap_by_ts: dict = {}
            for ts_us, label, allocated in host_heap[h]:
                heap_by_ts.setdefault(ts_us, {})[f"heap[{label}] B"] = allocated
            for ts_us, args in sorted(heap_by_ts.items()):
                events.append({
                    "ph": "C", "pid": pid_heap, "tid": 0,
                    "ts": ts_us, "name": "Heap", "args": args,
                })
        if h in host_stack:
            stack_by_ts: dict = {}
            for ts_us, tname, used in host_stack[h]:
                stack_by_ts.setdefault(ts_us, {})[tname] = used
            for ts_us, args in sorted(stack_by_ts.items()):
                labeled = {f"{t} (B used)": v for t, v in args.items()}
                events.append({
                    "ph": "C", "pid": pid_stack, "tid": 0,
                    "ts": ts_us, "name": "Stack", "args": labeled,
                })

    meta = []
    for h in all_hosts:
        pid_trace, pid_heap, pid_stack = host_pids[h]
        label = host_label(h)
        meta.append({"ph": "M", "pid": pid_trace, "tid": 0, "name": "process_name",
                     "args": {"name": label}})
        meta.append({"ph": "M", "pid": pid_heap, "tid": 0, "name": "process_name",
                     "args": {"name": f"{label} Heap"}})
        meta.append({"ph": "M", "pid": pid_stack, "tid": 0, "name": "process_name",
                     "args": {"name": f"{label} Stack"}})
        for name, tid in host_tid_maps.get(h, {}).items():
            meta.append({"ph": "M", "pid": pid_trace, "tid": tid,
                         "name": "thread_name", "args": {"name": name}})

    return meta + events


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", help="Binary CTF capture file")
    parser.add_argument("-o", "--output", default="-",
                        help="Output TEF JSON file (default: stdout)")
    parser.add_argument("--scopes-per-host", type=int, default=32,
                        help="Value of DXRT_PROFILING_MAX_SCOPES used in the build (default: 32)")
    args = parser.parse_args()

    with open(args.input, "rb") as f:
        data = f.read()

    events = convert(data, scopes_per_host=args.scopes_per_host)

    out = json.dumps(events, separators=(",", ":"))

    if args.output == "-":
        sys.stdout.write(out)
    else:
        with open(args.output, "w") as f:
            f.write(out)
        print(f"Written {len(events)} events to {args.output}", file=sys.stderr)


if __name__ == "__main__":
    main()
