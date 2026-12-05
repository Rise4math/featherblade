#!/usr/bin/env python3
"""Deterministic 48 kHz 16-bit Stereo PCM WAV BGM renderer, stem/3x-audition exporter, and verifier (#8)."""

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


def midi_hz(m):
    return 440.0 * (2.0 ** ((m - 69) / 12.0))


def fixed_seed(tag: str) -> int:
    return int.from_bytes(hashlib.sha256(tag.encode("utf-8")).digest()[:8], "big")


def add_wrapped(buf_l, buf_r, start_idx, val_l, val_r, n, loop):
    if loop:
        idx = start_idx % n
        buf_l[idx] += val_l
        buf_r[idx] += val_r
    elif 0 <= start_idx < n:
        buf_l[start_idx] += val_l
        buf_r[start_idx] += val_r


def normalize_stereo(buf_l, buf_r, target_dbfs=-2.0):
    n = len(buf_l)
    ml, mr = sum(buf_l) / n, sum(buf_r) / n
    buf_l = [x - ml for x in buf_l]
    buf_r = [x - mr for x in buf_r]
    peak = max(max(abs(x) for x in buf_l), max(abs(x) for x in buf_r)) or 1.0
    scale = (10.0 ** (target_dbfs / 20.0)) / peak
    return [x * scale for x in buf_l], [x * scale for x in buf_r]


def render_loop_track(cfg):
    bpm, bars = cfg["bpm"], cfg["bars"]
    dur_sec = (bars * 4) * 60.0 / bpm
    n = int(round(dur_sec * SR))
    step_sec = 60.0 / bpm / 4.0
    n_steps = bars * 16
    inten = cfg["intensity"]

    stems = {name: ([0.0] * n, [0.0] * n) for name in ("pad", "bass", "arp", "perc")}
    rng = random.Random(fixed_seed(cfg["id"]))

    pad_l, pad_r = stems["pad"]
    chords = cfg["chords"]
    bar_samples = n / bars
    for bar in range(bars):
        chord = chords[bar % len(chords)]
        start = int(round(bar * bar_samples))
        length = int(round(bar_samples * 1.12))
        for i in range(length):
            t = i / SR
            env = min(1.0, t / 0.14) * math.exp(-t * 0.95) * (0.13 + 0.05 * inten)
            vl = vr = 0.0
            for idx_n, m in enumerate(chord):
                f = midi_hz(m)
                w = math.sin(TWO_PI * f * t) + 0.10 * math.sin(TWO_PI * f * 2.0 * t)
                pan = -0.35 + 0.35 * idx_n
                vl += w * (0.65 - 0.2 * pan)
                vr += w * (0.65 + 0.2 * pan)
            add_wrapped(pad_l, pad_r, start + i, vl * env, vr * env, n, True)

    bass_l, bass_r = stems["bass"]
    bass_notes = cfg["bassNotes"]
    for step in range(n_steps):
        bar, pos = step // 16, step % 16
        play = (pos in (0, 3, 6, 8, 11, 14)) if inten < 0.8 else (pos % 2 == 0 or pos in (7, 15))
        if not play:
            continue
        start = int(round(step * step_sec * SR))
        f = midi_hz(bass_notes[bar % len(bass_notes)])
        length = int(SR * (0.20 if inten < 0.9 else 0.16))
        for i in range(length):
            t = i / SR
            env = min(1.0, t / 0.004) * math.exp(-t * (11.0 if inten < 0.9 else 14.0))
            val = (0.48 * math.sin(TWO_PI * f * t) + 0.18 * math.sin(TWO_PI * 2.0 * f * t)) * env
            add_wrapped(bass_l, bass_r, start + i, val, val, n, True)

    arp_l, arp_r = stems["arp"]
    arp = cfg["arpPattern"]
    for step in range(n_steps):
        pos = step % 16
        if inten < 0.75 and pos % 2 == 1 and pos not in (7, 15):
            continue
        start = int(round(step * step_sec * SR))
        m = arp[(step + (step // 16)) % len(arp)]
        f = midi_hz(m)
        length = int(SR * 0.24)
        pan = -0.55 if (step % 2 == 0) else 0.55
        gl, gr = math.cos((pan + 1) * math.pi / 4), math.sin((pan + 1) * math.pi / 4)
        for i in range(length):
            t = i / SR
            env = min(1.0, t / 0.003) * math.exp(-t * 14.5) * (0.20 + 0.08 * inten)
            pluck = math.sin(TWO_PI * f * t) + 0.35 * math.sin(TWO_PI * 2.0 * f * t) * math.exp(-t * 22.0)
            add_wrapped(arp_l, arp_r, start + i, pluck * env * gl, pluck * env * gr, n, True)

    perc_l, perc_r = stems["perc"]
    for step in range(n_steps):
        pos = step % 16
        start = int(round(step * step_sec * SR))
        kick_hits = (0, 8) if inten < 0.75 else ((0, 6, 8, 14) if inten < 0.9 else (0, 4, 8, 12, 14))
        if pos in kick_hits:
            klen = int(SR * 0.14)
            for i in range(klen):
                t = i / SR
                fk = 52.0 + 115.0 * math.exp(-t * 48.0)
                val = 0.55 * math.sin(TWO_PI * fk * t) * math.exp(-t * 24.0)
                add_wrapped(perc_l, perc_r, start + i, val, val, n, True)
        if pos in (4, 12):
            slen = int(SR * 0.11)
            for i in range(slen):
                t = i / SR
                nz = rng.uniform(-1.0, 1.0) * math.exp(-t * 42.0) * (0.22 + 0.12 * inten)
                tone = 0.20 * math.sin(TWO_PI * 210.0 * t) * math.exp(-t * 38.0)
                add_wrapped(perc_l, perc_r, start + i, nz + tone, nz + tone, n, True)
        if pos % 2 == 0 or inten >= 0.9:
            hlen = int(SR * 0.032)
            amp = (0.08 if pos % 4 == 2 else 0.045) * (1.35 if inten >= 0.9 else 1.0)
            for i in range(hlen):
                t = i / SR
                nz = rng.uniform(-1.0, 1.0) * math.exp(-t * 140.0) * amp
                add_wrapped(perc_l, perc_r, start + i, nz * 0.85, nz * 1.15, n, True)

    mix_l = [pad_l[i] + bass_l[i] + arp_l[i] + perc_l[i] for i in range(n)]
    mix_r = [pad_r[i] + bass_r[i] + arp_r[i] + perc_r[i] for i in range(n)]
    ml, mr = sum(mix_l) / n, sum(mix_r) / n
    mix_l = [x - ml for x in mix_l]
    mix_r = [x - mr for x in mix_r]
    peak = max(max(abs(x) for x in mix_l), max(abs(x) for x in mix_r)) or 1.0
    scale = (10.0 ** (-2.0 / 20.0)) / peak
    master = ([x * scale for x in mix_l], [x * scale for x in mix_r])
    scaled_stems = {
        name: ([x * scale for x in sl], [x * scale for x in sr])
        for name, (sl, sr) in stems.items()
    }
    return master, scaled_stems


def render_stinger(cfg):
    bpm = cfg["bpm"]
    dur_sec = cfg["bars"] * 4 * 60.0 / bpm + 0.65
    n = int(round(dur_sec * SR))
    buf_l, buf_r = [0.0] * n, [0.0] * n
    if cfg["id"] == "stinger_victory":
        events = [(0.00, [50, 62, 66]), (0.24, [57, 69, 73]), (0.48, [62, 66, 74, 78]), (0.96, [50, 62, 69, 74, 81])]
    else:
        events = [(0.00, [50, 62, 65]), (0.45, [48, 60, 64]), (0.95, [46, 58, 62]), (1.50, [38, 50, 57, 62])]

    for start_s, chord in events:
        s0 = int(round(start_s * SR))
        length = n - s0
        for idx, m in enumerate(chord):
            f = midi_hz(m)
            pan = -0.35 + 0.7 * (idx / max(1, len(chord) - 1))
            gl, gr = math.cos((pan + 1) * math.pi / 4), math.sin((pan + 1) * math.pi / 4)
            for i in range(length):
                t = i / SR
                env = min(1.0, t / 0.012) * math.exp(-t * 1.9) * 0.28
                val = (math.sin(TWO_PI * f * t) + 0.30 * math.sin(TWO_PI * 2 * f * t) * math.exp(-t * 4.0)) * env
                buf_l[s0 + i] += val * gl
                buf_r[s0 + i] += val * gr

    fi, fo = int(SR * 0.005), int(SR * 0.08)
    for i in range(fi):
        g = 0.5 * (1.0 - math.cos(math.pi * i / fi))
        buf_l[i] *= g; buf_r[i] *= g
    for i in range(fo):
        g = 0.5 * (1.0 - math.cos(math.pi * i / fo))
        buf_l[n - 1 - i] *= g; buf_r[n - 1 - i] *= g
    buf_l[0] = buf_r[0] = buf_l[-1] = buf_r[-1] = 0.0
    return normalize_stereo(buf_l, buf_r, -2.0), {}


def write_wav(path: Path, left, right):
    n = len(left)
    interleaved = []
    for i in range(n):
        interleaved.append(int(round(max(-1.0, min(1.0, left[i])) * 32767.0)))
        interleaved.append(int(round(max(-1.0, min(1.0, right[i])) * 32767.0)))
    raw = struct.pack(f"<{len(interleaved)}h", *interleaved)
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(SR)
        wf.writeframes(raw)


def inspect_wav(path: Path, check_seam: bool):
    with wave.open(str(path), "rb") as wf:
        ch, sw, sr, nf, comp = wf.getnchannels(), wf.getsampwidth(), wf.getframerate(), wf.getnframes(), wf.getcomptype()
        raw = wf.readframes(nf)
    samples = struct.unpack(f"<{nf * ch}h", raw)
    peak_i = max(abs(x) for x in samples)
    peak_db = 20.0 * math.log10(max(1, peak_i) / 32767.0)
    rms = math.sqrt(sum(x * x for x in samples) / len(samples)) / 32767.0
    rms_db = 20.0 * math.log10(max(1e-9, rms))
    assert sr == 48000 and sw == 2 and ch == 2 and comp == "NONE", f"Invalid WAV: {path}"
    assert peak_i < 32767 and peak_db <= -1.0, f"Peak violation: {path}"

    seam_info = None
    if check_seam:
        left = [samples[2 * i] / 32767.0 for i in range(nf)]
        right = [samples[2 * i + 1] / 32767.0 for i in range(nf)]
        seam_max = max(abs(left[0] - left[-1]), abs(right[0] - right[-1]))
        max_interior = max(
            max(abs(left[i] - left[i - 1]) for i in range(1, nf)),
            max(abs(right[i] - right[i - 1]) for i in range(1, nf)),
        )
        assert seam_max <= max_interior * 1.15, f"Loop seam click in {path}: {seam_max} vs {max_interior}"
        seam_info = {
            "numericalSeamStep": round(seam_max, 6),
            "interiorMaxStep": round(max_interior, 6),
            "numericalPass": True,
            "humanAudition": "pending_local_playback",
        }

    return {
        "file": str(path.name), "channels": ch, "sampleRate": sr, "bitDepth": sw * 8,
        "frames": nf, "durationSec": round(nf / sr, 4),
        "peakDbfs": round(peak_db, 2), "rmsDbfs": round(rms_db, 2),
        "loop": check_seam, "seamCheck": seam_info,
        "bytes": path.stat().st_size, "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
    }


def render_all(root: Path, exports: Path, include_stems: bool, include_audition_3x: bool):
    project = json.loads((root / "bgm_project.json").read_text(encoding="utf-8"))
    exports.mkdir(parents=True, exist_ok=True)
    report = []

    for cfg in project["tracks"]:
        (left, right), stems = render_loop_track(cfg) if cfg["loop"] else render_stinger(cfg)
        out_path = exports / cfg["file"]
        write_wav(out_path, left, right)
        info = inspect_wav(out_path, cfg["loop"])
        info["relPath"] = cfg["file"]
        info["bpm"] = cfg["bpm"]
        info["trigger"] = cfg["trigger"]
        report.append(info)

        if cfg["loop"] and include_audition_3x:
            aud_rel = f"Audition/{cfg['file'].replace('_Loop.wav', '_3xLoop.wav')}"
            aud_path = exports / aud_rel
            write_wav(aud_path, left * 3, right * 3)
            aud_info = inspect_wav(aud_path, False)
            aud_info["relPath"] = aud_rel
            aud_info["bpm"] = cfg["bpm"]
            aud_info["trigger"] = f"3x Audition for {cfg['file']}"
            report.append(aud_info)

        if cfg["loop"] and include_stems:
            base = cfg["file"].replace("_Loop.wav", "")
            for sname, (sl, sr) in stems.items():
                stem_rel = f"Stems/{base}_Stem_{sname}.wav"
                stem_path = exports / stem_rel
                write_wav(stem_path, sl, sr)
                s_info = inspect_wav(stem_path, True)
                s_info["relPath"] = stem_rel
                s_info["bpm"] = cfg["bpm"]
                s_info["trigger"] = f"Stem ({sname}) for {cfg['file']}"
                report.append(s_info)

    return report


def verify_against_baseline(exports: Path, baseline_path: Path, strict_sha: bool):
    expected = json.loads(baseline_path.read_text(encoding="utf-8"))
    errors = []
    for item in expected:
        rel = item.get("relPath", item["file"])
        wav_path = exports / rel
        if not wav_path.is_file():
            errors.append(f"Missing WAV: {rel}")
            continue
        actual = inspect_wav(wav_path, bool(item["loop"]))
        for field in ("channels", "sampleRate", "bitDepth", "frames", "bytes"):
            if actual[field] != item[field]:
                errors.append(f"{rel} {field}: actual={actual[field]} != baseline={item[field]}")
        if strict_sha and actual["sha256"] != item["sha256"]:
            errors.append(f"{rel} sha256 mismatch: actual={actual['sha256']} != baseline={item['sha256']}")
    if errors:
        print("FAIL BGM verification:\n" + "\n".join(errors), file=sys.stderr)
        return 1
    mode = "strict SHA-256 + numerical seam" if strict_sha else "acoustic + structural + numerical seam"
    print(f"PASS verified {len(expected)} BGM/stem/3x-audition WAV files ({mode})")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--render", action="store_true", help="Render WAV files only (default)")
    group.add_argument("--write-baseline", action="store_true", help="Render WAV files and write bgm_verification.json")
    group.add_argument("--verify", action="store_true", help="Independently verify Exports/ against bgm_verification.json")
    parser.add_argument("--stems", action="store_true", help="Also render 4 stems (pad/bass/arp/perc) per loop track")
    parser.add_argument("--audition-3x", action="store_true", help="Also render 3x concatenated audition tracks for loops")
    parser.add_argument("--strict-sha", action="store_true", help="Require exact SHA-256 match during --verify")
    parser.add_argument("--out-dir", type=Path, default=None, help="Override Exports directory")
    args = parser.parse_args()

    root = Path(__file__).resolve().parent
    exports = args.out_dir or (root / "Exports")
    baseline = root / "bgm_verification.json"

    if args.verify:
        return verify_against_baseline(exports, baseline, args.strict_sha)
    report = render_all(root, exports, args.stems, args.audition_3x)
    if args.write_baseline:
        baseline.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(f"PASS rendered {len(report)} BGM WAV files and updated {baseline.name}")
    else:
        print(f"PASS rendered {len(report)} BGM WAV files in {exports} (baseline untouched)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
