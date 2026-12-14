#!/usr/bin/env python3
"""Decode DialUp/CacheBench Manchester telemetry WAV into SDRAM benchmark numbers.

Frame format is the shared 15-word DialUpIn frame: 0xAAAAAAAA, 0x1ACFFC1D,
w[2] type/count/index, w[5] address, w[6..13] payload, w[14] CRC marker.
CacheBench transmits its result array (DU_MAGIC 0x4469616C) as an 8-word
register dump; res[0]=L1 delta, res[2]=L2 delta, res[4]=coldest SDRAM delta,
res[6]=phase, res[7]=DU_MAGIC.
"""
from __future__ import annotations

import argparse
import json
import struct
import wave
from pathlib import Path

SYNC0 = 0xAAAAAAAA
SYNC1 = 0x1ACFFC1D
DU_MAGIC = 0x4469616C
WORDS = 15


def read_frames(path: Path) -> list[tuple[int, int, list[int]]]:
    with wave.open(str(path), "rb") as w:
        if w.getnchannels() != 2:
            raise SystemExit(f"expected stereo WAV, got {w.getnchannels()} channels")
        width = w.getsampwidth()
        raw = w.readframes(w.getnframes())
    step = w.getnchannels() * width
    if width == 2:
        def sample(i: int) -> int:
            return struct.unpack_from("<h", raw, i * step)[0]
    elif width == 3:
        def sample(i: int) -> int:
            return int.from_bytes(raw[i * step:i * step + 3], "little", signed=True)
    else:
        raise SystemExit(f"unsupported sample width {width}")

    nframes = len(raw) // step
    bits: list[int] = []
    for start in range(0, nframes - 7, 8):
        # Manchester: first half of the block carries the bit level.
        half = [sample(start + i) for i in range(4)]
        bits.append(1 if sum(half) > 0 else 0)

    def word_at(pos: int) -> int:
        v = 0
        for k in range(32):
            v = (v << 1) | bits[pos + k]
        return v

    frames: list[tuple[int, int, list[int]]] = []
    for pos in range(0, len(bits) - WORDS * 32 + 1):
        if word_at(pos) != SYNC0 or word_at(pos + 32) != SYNC1:
            continue
        words = [word_at(pos + 32 * i) for i in range(WORDS)]
        if words[14] & 0xFFFF == 0xAAAA:
            frames.append((words[2] >> 24, words[5], words[6:14]))
        pos += WORDS * 32 - 1
    return frames


def crc16_word(crc: int, v: int) -> int:
    for shift in (0, 8, 16, 24):
        b = (v >> shift) & 0xFF
        crc ^= b
        for _ in range(8):
            crc = ((crc >> 1) ^ 0xA001) if (crc & 1) else (crc >> 1)
    return crc & 0xFFFF


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("wav")
    ap.add_argument("--out", help="write JSON here")
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()

    frames = read_frames(Path(args.wav))
    info = None
    results: dict[int, dict] = {}
    bad_crc = 0
    for typ, addr, payload in frames:
        # CRC words are w[2..13], payload is w[6..13]; recompute from full word list if needed.
        if typ == 0 and addr == DU_MAGIC:
            info = {
                "version": payload[0], "entries": payload[1], "total_words": payload[2],
                "cycles": payload[3], "samples_per_bit": payload[4], "tsch": payload[5],
            }
        elif typ == 1 and payload[7] == DU_MAGIC:
            phase = payload[6] & 3
            rec = {
                "l1_or_l2": payload[0], "acc0": payload[1],
                "l2_or_sdram": payload[2], "acc1": payload[3],
                "sdram_or_l1": payload[4], "acc2": payload[5],
                "phase": phase, "magic": payload[7],
            }
            metric = {0: rec["l1_or_l2"], 1: rec["l2_or_sdram"], 2: rec["sdram_or_l1"]}.get(phase, 0)
            old_metric = results.get("_metric", {}).get(phase, -1)
            if phase not in results or metric > old_metric:
                results[phase] = rec
                results.setdefault("_metric", {})[phase] = metric
        else:
            if args.verbose:
                print(f"frame type={typ} addr={addr:08X} payload={[hex(x) for x in payload]}")

    out = {"frames": len(frames), "info": info, "results": {str(k): v for k, v in sorted(((k, v) for k, v in results.items() if k != "_metric"), key=lambda kv: int(kv[0]))}}
    if results:
        out["summary"] = {
            "l1_hit_total": results.get(0, {}).get("l1_or_l2"),
            "l2_hit_total": results.get(1, {}).get("l2_or_sdram"),
            "sdram_line_total": max((r.get("sdram_or_l1", 0) for r in results.values()), default=0),
        }
    text = json.dumps(out, indent=2, ensure_ascii=False)
    if args.out:
        Path(args.out).write_text(text + "\n", encoding="utf-8")
    else:
        print(text)


if __name__ == "__main__":
    main()
