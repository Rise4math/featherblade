#!/usr/bin/env python3
"""Deterministic 48 kHz 16-bit PCM WAV SFX renderer, baseline generator, and independent verifier (#7)."""

import argparse
import hashlib
import json
import math
from pathlib import Path
import random
import struct
import sys
import wave

SR = 48000
TWO_PI = 2.0 * math.pi


def bp_noise(n, seed, f_center, q=2.5):
    rng = random.Random(seed)
    w0 = TWO_PI * f_center / SR
    alpha = math.sin(w0) / (2.0 * q)
    b0, b1, b2 = alpha, 0.0, -alpha
    a0, a1, a2 = 1.0 + alpha, -2.0 * math.cos(w0), 1.0 - alpha
    b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0
    x1 = x2 = y1 = y2 = 0.0
    out = [0.0] * n
    for i in range(n):
        x0 = rng.uniform(-1.0, 1.0)
        y0 = b0 * x0 + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, x0, y1, y0
        out[i] = y0
    return out


def apply_fades_and_normalize(samples, target_dbfs=-2.0, fade_in_ms=1.5, fade_out_ms=12.0):
    n = len(samples)
    if n == 0:
        return samples
    mean = sum(samples) / n
    samples = [s - mean for s in samples]
    fi = min(n // 4, max(1, int(SR * fade_in_ms / 1000.0)))
    fo = min(n // 3, max(1, int(SR * fade_out_ms / 1000.0)))
    for i in range(fi):
        samples[i] *= 0.5 * (1.0 - math.cos(math.pi * i / fi))
    for i in range(fo):
        idx = n - 1 - i
        samples[idx] *= 0.5 * (1.0 - math.cos(math.pi * i / fo))
    samples[0] = 0.0
    samples[-1] = 0.0
    peak = max(abs(s) for s in samples) or 1.0
    scale = (10.0 ** (target_dbfs / 20.0)) / peak
    return [s * scale for s in samples]


def synth_hit(seed, pitch):
    n = int(SR * 0.22)
    snap = bp_noise(n, seed, 2400 * pitch, q=1.8)
    air = bp_noise(n, seed + 17, 900 * pitch, q=1.2)
    out = [0.0] * n
    for i in range(n):
        t = i / SR
        f1 = (670.0 + 180.0 * math.exp(-t * 90.0)) * pitch
        f2 = 1390.0 * pitch
        body = math.sin(TWO_PI * f1 * t) * math.exp(-t * 26.0)
        overtone = 0.42 * math.sin(TWO_PI * f2 * t) * math.exp(-t * 42.0)
        cork = 0.55 * math.sin(TWO_PI * (240.0 + 420.0 * math.exp(-t * 140.0)) * t) * math.exp(-t * 65.0)
        out[i] = body + overtone + cork + 0.85 * snap[i] * math.exp(-t * 75.0) + 0.25 * air[i] * math.exp(-t * 20.0)
    return [apply_fades_and_normalize(out, -2.0, 1.0, 14.0)]


def synth_smash(seed, pitch):
    n = int(SR * 0.34)
    crack = bp_noise(n, seed, 3200 * pitch, q=1.4)
    whoosh = bp_noise(n, seed + 31, 650 * pitch, q=1.0)
    out = [0.0] * n
    for i in range(n):
        t = i / SR
        sub = 0.95 * math.sin(TWO_PI * (145.0 + 280.0 * math.exp(-t * 70.0)) * t) * math.exp(-t * 18.0)
        ping = 0.85 * math.sin(TWO_PI * (760.0 + 260.0 * math.exp(-t * 80.0)) * pitch * t) * math.exp(-t * 20.0)
        bright = 0.45 * math.sin(TWO_PI * 1680.0 * pitch * t) * math.exp(-t * 34.0)
        wind_env = math.sin(min(1.0, t / 0.04) * math.pi * 0.5) * math.exp(-t * 11.0)
        out[i] = math.tanh(1.35 * (sub + ping + bright + 1.1 * crack[i] * math.exp(-t * 58.0))) + 0.45 * whoosh[i] * wind_env
    return [apply_fades_and_normalize(out, -1.5, 1.0, 18.0)]


def synth_perfect(seed, pitch):
    n = int(SR * 0.46)
    snap = bp_noise(n, seed, 3600 * pitch, q=2.0)
    out = [0.0] * n
    for i in range(n):
        t = i / SR
        impact = 0.85 * math.sin(TWO_PI * (220.0 + 520.0 * math.exp(-t * 110.0)) * t) * math.exp(-t * 35.0)
        c1 = 0.65 * math.sin(TWO_PI * 1046.5 * pitch * t) * math.exp(-t * 8.5)
        c2 = 0.48 * math.sin(TWO_PI * 1567.98 * pitch * t) * math.exp(-t * 10.5)
        c3 = 0.30 * math.sin(TWO_PI * 2093.0 * pitch * t) * math.exp(-t * 13.0)
        out[i] = impact + c1 + c2 + c3 + 0.80 * snap[i] * math.exp(-t * 68.0)
    return [apply_fades_and_normalize(out, -1.5, 1.0, 24.0)]


def synth_rescue(seed, pitch):
    n = int(SR * 0.28)
    scrape = bp_noise(n, seed, 1150 * pitch, q=2.2)
    out = [0.0] * n
    for i in range(n):
        t = i / SR
        f_up = (310.0 + 240.0 * (1.0 - math.exp(-t * 14.0))) * pitch
        thud = 0.85 * math.sin(TWO_PI * 195.0 * pitch * t) * math.exp(-t * 28.0)
        lift = 0.55 * math.sin(TWO_PI * f_up * t) * math.exp(-t * 13.0)
        out[i] = thud + lift + 0.45 * scrape[i] * math.exp(-t * 32.0)
    return [apply_fades_and_normalize(out, -2.5, 1.5, 18.0)]


def synth_dash(seed, pitch):
    n = int(SR * 0.26)
    whoosh = bp_noise(n, seed, 880 * pitch, q=1.1)
    squeak = bp_noise(n, seed + 23, 2850 * pitch, q=8.0)
    out = [0.0] * n
    for i in range(n):
        t = i / SR
        w_env = math.sin(math.pi * min(1.0, t / 0.24)) ** 1.3
        sq_env = math.exp(-((t - 0.045) / 0.018) ** 2)
        out[i] = 0.90 * whoosh[i] * w_env + 0.32 * squeak[i] * sq_env
    return [apply_fades_and_normalize(out, -2.5, 2.0, 20.0)]


def synth_tape(seed, pitch):
    n = int(SR * 0.24)
    flick = bp_noise(n, seed, 1800 * pitch, q=2.4)
    out = [0.0] * n
    for i in range(n):
        t = i / SR
        cord = 0.75 * math.sin(TWO_PI * (265.0 + 35.0 * math.sin(TWO_PI * 18.0 * t)) * pitch * t) * math.exp(-t * 22.0)
        twang = 0.45 * math.sin(TWO_PI * 540.0 * pitch * t) * math.exp(-t * 32.0)
        out[i] = cord + twang + 0.75 * flick[i] * math.exp(-t * 60.0)
    return [apply_fades_and_normalize(out, -2.5, 1.0, 16.0)]


def synth_landing(seed, pitch):
    n = int(SR * 0.18)
    tap = bp_noise(n, seed, 1400 * pitch, q=1.8)
    out = [0.0] * n
    for i in range(n):
        t = i / SR
        thump = 0.90 * math.sin(TWO_PI * (120.0 + 160.0 * math.exp(-t * 95.0)) * pitch * t) * math.exp(-t * 36.0)
        wood = 0.42 * math.sin(TWO_PI * 410.0 * pitch * t) * math.exp(-t * 50.0)
        out[i] = thump + wood + 0.45 * tap[i] * math.exp(-t * 85.0)
    return [apply_fades_and_normalize(out, -3.0, 1.0, 14.0)]


def synth_point_win(seed, pitch):
    n = int(SR * 0.55)
    notes = [(0.00, 587.33), (0.08, 739.99), (0.16, 880.00), (0.24, 1174.66)]
    left, right = [0.0] * n, [0.0] * n
    for idx, (start, freq) in enumerate(notes):
        pan = -0.25 + 0.5 * (idx / (len(notes) - 1))
        gl, gr = math.cos((pan + 1) * math.pi / 4), math.sin((pan + 1) * math.pi / 4)
        s0 = int(start * SR)
        for i in range(s0, n):
            t = (i - s0) / SR
            env = min(1.0, t / 0.006) * math.exp(-t * 7.5)
            val = (0.7 * math.sin(TWO_PI * freq * t) + 0.25 * math.sin(TWO_PI * 2 * freq * t)) * env
            left[i] += val * gl
            right[i] += val * gr
    return [apply_fades_and_normalize(left, -2.5, 2.0, 28.0), apply_fades_and_normalize(right, -2.5, 2.0, 28.0)]


def synth_point_lose(seed, pitch):
    n = int(SR * 0.52)
    notes = [(0.00, 440.0), (0.14, 349.23)]
    left, right = [0.0] * n, [0.0] * n
    for idx, (start, freq) in enumerate(notes):
        s0 = int(start * SR)
        for i in range(s0, n):
            t = (i - s0) / SR
            env = min(1.0, t / 0.01) * math.exp(-t * 6.5)
            val = (0.75 * math.sin(TWO_PI * freq * t) + 0.20 * math.sin(TWO_PI * 1.5 * freq * t)) * env
            left[i] += val * (0.85 if idx == 0 else 0.75)
            right[i] += val * (0.75 if idx == 0 else 0.85)
    return [apply_fades_and_normalize(left, -3.0, 2.0, 30.0), apply_fades_and_normalize(right, -3.0, 2.0, 30.0)]


def synth_blessing(seed, pitch):
    n = int(SR * 0.85)
    notes = [(0.00, 587.33), (0.07, 880.00), (0.14, 1174.66), (0.21, 1479.98), (0.28, 1760.00)]
    left, right = [0.0] * n, [0.0] * n
    for idx, (start, freq) in enumerate(notes):
        pan = -0.4 + 0.8 * (idx / (len(notes) - 1))
        gl, gr = math.cos((pan + 1) * math.pi / 4), math.sin((pan + 1) * math.pi / 4)
        s0 = int(start * SR)
        for i in range(s0, n):
            t = (i - s0) / SR
            env = min(1.0, t / 0.008) * math.exp(-t * 4.8)
            val = (0.65 * math.sin(TWO_PI * freq * t) + 0.25 * math.sin(TWO_PI * 2 * freq * t) * math.exp(-t * 9.0)) * env
            left[i] += val * gl
            right[i] += val * gr
    for i in range(n):
        t = i / SR
        swell = 0.28 * math.sin(TWO_PI * 146.83 * t) * math.sin(min(1.0, t / 0.18) * math.pi * 0.5) * math.exp(-t * 3.2)
        left[i] += swell
        right[i] += swell
    return [apply_fades_and_normalize(left, -2.0, 3.0, 40.0), apply_fades_and_normalize(right, -2.0, 3.0, 40.0)]


RECIPES = {
    "hit": synth_hit, "smash": synth_smash, "perfect": synth_perfect, "rescue": synth_rescue,
    "dash": synth_dash, "tape": synth_tape, "landing": synth_landing,
    "point_win": synth_point_win, "point_lose": synth_point_lose, "blessing": synth_blessing,
}


def write_wav(path: Path, chans):
    n_ch, n_frames = len(chans), len(chans[0])
    interleaved = []
    for i in range(n_frames):
        for c in range(n_ch):
            interleaved.append(int(round(max(-1.0, min(1.0, chans[c][i])) * 32767.0)))
    raw = struct.pack(f"<{len(interleaved)}h", *interleaved)
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(n_ch)
        wf.setsampwidth(2)
        wf.setframerate(SR)
        wf.writeframes(raw)


def inspect_wav(path: Path):
    with wave.open(str(path), "rb") as wf:
        ch, sw, sr, nf, comp = wf.getnchannels(), wf.getsampwidth(), wf.getframerate(), wf.getnframes(), wf.getcomptype()
        raw = wf.readframes(nf)
    samples = struct.unpack(f"<{nf * ch}h", raw)
    peak_i = max(abs(x) for x in samples)
    peak_db = 20.0 * math.log10(max(1, peak_i) / 32767.0)
    rms = math.sqrt(sum(x * x for x in samples) / len(samples)) / 32767.0
    rms_db = 20.0 * math.log10(max(1e-9, rms))
    dc = (sum(samples) / len(samples)) / 32767.0
    start_max = max(abs(x) for x in samples[:ch])
    end_max = max(abs(x) for x in samples[-ch:])
    assert sr == 48000 and sw == 2 and comp == "NONE", f"Invalid WAV format: {path}"
    assert peak_i < 32767 and peak_db <= -1.0, f"Clipping or headroom violation: {path} ({peak_db:.2f} dBFS)"
    assert start_max == 0 and end_max == 0, f"Non-zero boundary sample: {path}"
    return {
        "file": path.name, "channels": ch, "sampleRate": sr, "bitDepth": sw * 8,
        "durationSec": round(nf / sr, 4), "peakDbfs": round(peak_db, 2),
        "rmsDbfs": round(rms_db, 2), "dcOffset": round(dc, 6),
        "bytes": path.stat().st_size, "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
    }


def render_all(root: Path, exports: Path):
    project = json.loads((root / "sfx_project.json").read_text(encoding="utf-8"))
    exports.mkdir(parents=True, exist_ok=True)
    report = []
    reel_l, reel_r = [], []
    gap = [0.0] * int(SR * 0.30)
    for cue in project["cues"]:
        chans = RECIPES[cue["recipe"]](cue["seed"], cue["pitch"])
        out_path = exports / cue["file"]
        write_wav(out_path, chans)
        info = inspect_wav(out_path)
        info["hook"] = cue["hook"]
        report.append(info)
        if len(chans) == 1:
            reel_l.extend(chans[0]); reel_r.extend(chans[0])
        else:
            reel_l.extend(chans[0]); reel_r.extend(chans[1])
        reel_l.extend(gap); reel_r.extend(gap)
    reel_path = exports / "SFX_Preview_Reel.wav"
    write_wav(reel_path, [reel_l, reel_r])
    reel_info = inspect_wav(reel_path)
    reel_info["hook"] = "PreviewReel"
    report.append(reel_info)
    return report


def verify_against_baseline(exports: Path, baseline_path: Path, strict_sha: bool):
    expected = json.loads(baseline_path.read_text(encoding="utf-8"))
    errors = []
    for item in expected:
        wav_path = exports / item["file"]
        if not wav_path.is_file():
            errors.append(f"Missing WAV: {item['file']}")
            continue
        actual = inspect_wav(wav_path)
        for field in ("channels", "sampleRate", "bitDepth", "durationSec", "bytes"):
            if actual[field] != item[field]:
                errors.append(f"{item['file']} {field}: actual={actual[field]} != baseline={item[field]}")
        if strict_sha and actual["sha256"] != item["sha256"]:
            errors.append(f"{item['file']} sha256 mismatch: actual={actual['sha256']} != baseline={item['sha256']}")
    if errors:
        print("FAIL SFX verification:\n" + "\n".join(errors), file=sys.stderr)
        return 1
    mode = "strict SHA-256 + acoustic" if strict_sha else "acoustic + structural"
    print(f"PASS verified {len(expected)} SFX WAV files ({mode})")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--render", action="store_true", help="Render WAV files only (default)")
    group.add_argument("--write-baseline", action="store_true", help="Render WAV files and write sfx_verification.json")
    group.add_argument("--verify", action="store_true", help="Independently verify existing Exports/ against sfx_verification.json")
    parser.add_argument("--strict-sha", action="store_true", help="Require exact SHA-256 match during --verify")
    parser.add_argument("--out-dir", type=Path, default=None, help="Override Exports directory")
    args = parser.parse_args()

    root = Path(__file__).resolve().parent
    exports = args.out_dir or (root / "Exports")
    baseline = root / "sfx_verification.json"

    if args.verify:
        return verify_against_baseline(exports, baseline, args.strict_sha)
    report = render_all(root, exports)
    if args.write_baseline:
        baseline.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(f"PASS rendered {len(report)} SFX WAV files and updated {baseline.name}")
    else:
        print(f"PASS rendered {len(report)} SFX WAV files in {exports} (baseline untouched)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
