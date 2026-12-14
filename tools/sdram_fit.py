#!/usr/bin/env python3
"""Fit -cachepen automatically against a CacheBench WAV target.

Runs c6xzdl with candidate penalties, decodes telemetry with sdram_decode.py,
and minimizes relative error against L1/L2/SDRAM totals from the target JSON.
No manual per-timing firmware builds are needed.
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
import tempfile
import wave
import struct
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from sdram_decode import read_frames  # noqa: E402

ROOT = HERE.parent
C6XZDL = ROOT / "emulator" / "build" / "c6xzdl.exe"
ZDL = ROOT.parent / "zdlnew" / "CacheBench.ZDL"


def make_silent(path: Path, seconds: float = 2.0) -> None:
    n = int(44100 * seconds)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(2); w.setsampwidth(3); w.setframerate(44100)
        w.writeframes(bytes(n * 6))


def metrics(wav: Path) -> dict[str, int]:
    frames = read_frames(wav)
    res: dict[int, dict] = {}
    for typ, addr, p in frames:
        if typ != 1 or p[7] != 0x4469616C:
            continue
        phase = p[6] & 3
        metric = {0: p[0], 1: p[2], 2: p[4]}.get(phase, 0)
        if phase not in res or metric > res[phase][1]:
            res[phase] = (p, metric)
    if len(res) < 3:
        raise SystemExit(f"only {len(res)} phases decoded from {wav}")
    return {
        "l1": res[0][1],
        "l2": res[1][1],
        "sdram": res[2][1],
    }


def run_pen(pen: tuple[int, int, int, int], silent: Path, work: Path) -> dict[str, int]:
    out = work / f"tel_{pen[0]}_{pen[1]}_{pen[2]}_{pen[3]}.wav"
    f32 = work / "out.f32"
    cmd = [str(C6XZDL), str(ZDL), str(silent), str(f32), "0", "30", "--fw-stubs",
           "--cachepen", ":".join(str(x) for x in pen), "--wav", str(out)]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        raise SystemExit(f"c6xzdl failed: {r.stderr[-2000:]}")
    return metrics(out)


def score(m: dict[str, int], target: dict[str, int]) -> float:
    return sum(((m[k] - target[k]) / max(1, target[k])) ** 2 for k in ("l1", "l2", "sdram"))


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--target", required=True, help="JSON with results.l1_hit_total/l2_hit_total/sdram_line_total")
    ap.add_argument("--out", help="write fitted result here")
    ap.add_argument("--start", default="5:3:385:40")
    args = ap.parse_args()

    data = json.loads(Path(args.target).read_text(encoding="utf-8"))
    r = data.get("results", data)
    target = {
        "l1": int(r["l1_hit_total"]),
        "l2": int(r["l2_hit_total"]),
        "sdram": int(r["sdram_line_total"]),
    }
    pen = tuple(int(x) for x in args.start.split(":"))
    with tempfile.TemporaryDirectory() as td:
        work = Path(td)
        silent = work / "silent.wav"
        make_silent(silent)
        best = run_pen(pen, silent, work)
        best_score = score(best, target)
        print(f"start {pen}: {best} score={best_score:.5f}", flush=True)

        grids = {
            1: list(range(1, 21)),
            2: list(range(60, 501, 10)) + list(range(370, 401, 2)),
            0: list(range(1, 21)),
        }
        for _ in range(2):
            for idx, values in grids.items():
                for v in values:
                    cand = list(pen); cand[idx] = v; cand = tuple(cand)
                    if cand == pen:
                        continue
                    m = run_pen(cand, silent, work)
                    s = score(m, target)
                    if s < best_score:
                        pen, best, best_score = cand, m, s
                        print(f"  better {pen}: {m} score={best_score:.5f}", flush=True)

    out = {"penalty": ":".join(str(x) for x in pen), "metrics": best,
           "target": target, "score": best_score}
    text = json.dumps(out, indent=2, ensure_ascii=False) + "\n"
    if args.out:
        Path(args.out).write_text(text, encoding="utf-8")
    print(text)


if __name__ == "__main__":
    main()
