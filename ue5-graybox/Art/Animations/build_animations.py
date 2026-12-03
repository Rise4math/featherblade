#!/usr/bin/env python3
"""Deterministic 30 fps glTF 2.0 shared-skeleton animation generator & validator for Issue #6."""

import argparse
import base64
import hashlib
import json
import math
from pathlib import Path
import struct
import sys

TWO_PI = 2.0 * math.pi


def euler_xyz_to_quat(rx_deg: float, ry_deg: float, rz_deg: float):
    rx, ry, rz = math.radians(rx_deg) * 0.5, math.radians(ry_deg) * 0.5, math.radians(rz_deg) * 0.5
    cx, sx = math.cos(rx), math.sin(rx)
    cy, sy = math.cos(ry), math.sin(ry)
    cz, sz = math.cos(rz), math.sin(rz)
    qx = sx * cy * cz - cx * sy * sz
    qy = cx * sy * cz + sx * cy * sz
    qz = cx * cy * sz - sx * sy * cz
    qw = cx * cy * cz + sx * sy * sz
    n = math.sqrt(qx * qx + qy * qy + qz * qz + qw * qw) or 1.0
    return (qx / n, qy / n, qz / n, qw / n)


def sample_pose(style: str, u: float):
    s = math.sin(TWO_PI * u)
    c = math.cos(TWO_PI * u)
    if style == "idle":
        return {
            "spine": (3.0 + 2.0 * s, 0.0, 0.0),
            "upperarm_r": (-18.0 + 4.0 * s, -8.0, -10.0),
            "forearm_r": (-28.0 + 3.0 * c, 0.0, 0.0),
            "upperarm_l": (8.0 - 3.0 * s, 6.0, 10.0),
        }
    if style == "run":
        return {
            "pelvis": (6.0, 8.0 * s, 3.0 * c),
            "spine": (10.0, -6.0 * s, 0.0),
            "thigh_l": (36.0 * s, 0.0, 0.0),
            "shin_l": (max(0.0, -45.0 * c), 0.0, 0.0),
            "thigh_r": (-36.0 * s, 0.0, 0.0),
            "shin_r": (max(0.0, 45.0 * c), 0.0, 0.0),
            "upperarm_l": (-28.0 * s, 0.0, 8.0),
            "upperarm_r": (-20.0 + 18.0 * s, -10.0, -12.0),
            "forearm_r": (-35.0, 0.0, 0.0),
        }
    if style == "swing":
        whip = math.sin(math.pi * min(1.0, max(0.0, (u - 0.15) / 0.65)))
        return {
            "spine": (-10.0 + 26.0 * whip, -24.0 + 52.0 * whip, 0.0),
            "upperarm_r": (-115.0 + 140.0 * whip, -22.0 + 35.0 * whip, -25.0),
            "forearm_r": (-55.0 + 42.0 * whip, 0.0, 0.0),
            "hand_r": (-25.0 + 55.0 * whip, 0.0, 0.0),
        }
    if style == "perfect":
        snap = math.sin(math.pi * min(1.0, u / 0.80))
        return {
            "spine": (-8.0 + 22.0 * snap, -32.0 + 68.0 * snap, 6.0 * snap),
            "upperarm_r": (-95.0 + 155.0 * snap, -30.0 + 55.0 * snap, -18.0),
            "forearm_r": (-62.0 + 52.0 * snap, 0.0, 0.0),
            "hand_r": (-35.0 + 70.0 * snap, 10.0 * snap, 0.0),
        }
    if style == "rescue":
        lift = math.sin(math.pi * u)
        return {
            "pelvis": (22.0 * lift, 0.0, 0.0),
            "spine": (24.0 * lift, -14.0 + 28.0 * lift, 0.0),
            "thigh_r": (-38.0 * lift, 0.0, 0.0),
            "shin_r": (42.0 * lift, 0.0, 0.0),
            "upperarm_r": (35.0 - 85.0 * lift, -10.0, -28.0),
            "forearm_r": (-20.0 - 30.0 * lift, 0.0, 0.0),
        }
    if style == "dash_rescue":
        lunge = math.sin(math.pi * min(1.0, u / 0.90))
        return {
            "pelvis": (28.0 * lunge, -15.0 * lunge, 0.0),
            "spine": (30.0 * lunge, 22.0 * lunge, -10.0 * lunge),
            "thigh_r": (-52.0 * lunge, 0.0, 0.0),
            "shin_r": (48.0 * lunge, 0.0, 0.0),
            "thigh_l": (38.0 * lunge, 0.0, 0.0),
            "upperarm_r": (-45.0 - 55.0 * lunge, -18.0, -32.0),
            "forearm_r": (-12.0, 0.0, 0.0),
            "hand_r": (-18.0 + 38.0 * lunge, 0.0, 0.0),
        }
    if style == "skill":
        whip = math.sin(math.pi * min(1.0, max(0.0, (u - 0.12) / 0.70)))
        return {
            "spine": (-22.0 + 48.0 * whip, -35.0 + 75.0 * whip, 8.0 * whip),
            "upperarm_r": (-148.0 + 185.0 * whip, -15.0 + 35.0 * whip, -20.0),
            "forearm_r": (-70.0 + 62.0 * whip, 0.0, 0.0),
            "hand_r": (-35.0 + 80.0 * whip, 0.0, 0.0),
            "thigh_l": (-22.0 * whip, 0.0, 0.0),
            "thigh_r": (-18.0 * whip, 0.0, 0.0),
        }
    if style == "stagger":
        recoil = math.sin(math.pi * u)
        return {
            "pelvis": (-10.0 * recoil, 0.0, 12.0 * recoil),
            "spine": (-18.0 * recoil, 16.0 * recoil, 14.0 * recoil),
            "upperarm_l": (22.0 * recoil, 0.0, 35.0 * recoil),
            "upperarm_r": (15.0 * recoil, 0.0, -35.0 * recoil),
        }
    raise ValueError(f"Unknown style: {style}")


def build_anim_gltf(skel, clip_cfg, fps: int):
    idx_by_name = {j["name"]: i for i, j in enumerate(skel)}
    frames = clip_cfg["frames"]
    times = [round(f / fps, 6) for f in range(frames + 1)]
    animated_joints = sorted({j for f in range(frames + 1) for j in sample_pose(clip_cfg["style"], f / frames).keys()})

    buf = bytearray()
    buffer_views = []
    accessors = []

    def append_view(raw: bytes):
        while len(buf) % 4 != 0:
            buf.append(0)
        off = len(buf)
        buf.extend(raw)
        buffer_views.append({"buffer": 0, "byteOffset": off, "byteLength": len(raw)})
        return len(buffer_views) - 1

    t_bv = append_view(struct.pack(f"<{len(times)}f", *times))
    t_acc = len(accessors)
    accessors.append({"bufferView": t_bv, "componentType": 5126, "count": len(times), "type": "SCALAR", "min": [times[0]], "max": [times[-1]]})

    channels = []
    samplers = []
    for jname in animated_joints:
        quats = []
        for f in range(frames + 1):
            u = f / frames
            pose = sample_pose(clip_cfg["style"], u)
            rx, ry, rz = pose.get(jname, (0.0, 0.0, 0.0))
            quats.append(euler_xyz_to_quat(rx, ry, rz))
        q_raw = b"".join(struct.pack("<4f", *q) for q in quats)
        q_bv = append_view(q_raw)
        q_acc = len(accessors)
        accessors.append({"bufferView": q_bv, "componentType": 5126, "count": len(quats), "type": "VEC4"})
        s_idx = len(samplers)
        samplers.append({"input": t_acc, "interpolation": "LINEAR", "output": q_acc})
        channels.append({"sampler": s_idx, "target": {"node": idx_by_name[jname], "path": "rotation"}})

    nodes = []
    children_map = {i: [] for i in range(len(skel))}
    for i, j in enumerate(skel):
        if j["parent"] >= 0:
            children_map[j["parent"]].append(i)
    for i, j in enumerate(skel):
        px, py, pz = j["pos"]
        if j["parent"] >= 0:
            par_x, par_y, par_z = skel[j["parent"]]["pos"]
            rel = [round(px - par_x, 6), round(py - par_y, 6), round(pz - par_z, 6)]
        else:
            rel = [round(px, 6), round(py, 6), round(pz, 6)]
        node = {"name": j["name"], "translation": rel}
        if children_map[i]:
            node["children"] = children_map[i]
        nodes.append(node)

    uri = "data:application/octet-stream;base64," + base64.b64encode(bytes(buf)).decode("ascii")
    return {
        "asset": {"version": "2.0", "generator": "FoldedFeather build_animations.py (Issue #6)"},
        "scene": 0,
        "scenes": [{"name": clip_cfg["name"], "nodes": [0]}],
        "nodes": nodes,
        "animations": [{"name": clip_cfg["name"], "channels": channels, "samplers": samplers}],
        "accessors": accessors,
        "bufferViews": buffer_views,
        "buffers": [{"byteLength": len(buf), "uri": uri}],
    }


def inspect_anim_gltf(path: Path):
    doc = json.loads(path.read_text(encoding="utf-8"))
    assert doc["asset"]["version"] == "2.0"
    joint_names = [n["name"] for n in doc["nodes"]]
    assert len(joint_names) == 17 and "root" in joint_names and "hand_r_socket" in joint_names
    anim = doc["animations"][0]
    raw_buf = base64.b64decode(doc["buffers"][0]["uri"].split(",", 1)[1])

    for ch in anim["channels"]:
        assert not (ch["target"]["node"] == 0 and ch["target"]["path"] == "translation"), f"Non-in-place root in {path}"

    t_acc = doc["accessors"][anim["samplers"][0]["input"]]
    t_bv = doc["bufferViews"][t_acc["bufferView"]]
    times = struct.unpack_from(f"<{t_acc['count']}f", raw_buf, t_bv["byteOffset"])
    assert all(times[i] < times[i + 1] for i in range(len(times) - 1)), f"Non-monotonic timestamps in {path}"

    for samp in anim["samplers"]:
        q_acc = doc["accessors"][samp["output"]]
        q_bv = doc["bufferViews"][q_acc["bufferView"]]
        vals = struct.unpack_from(f"<{q_acc['count'] * 4}f", raw_buf, q_bv["byteOffset"])
        for i in range(q_acc["count"]):
            qx, qy, qz, qw = vals[4 * i:4 * i + 4]
            norm = math.sqrt(qx * qx + qy * qy + qz * qz + qw * qw)
            assert abs(norm - 1.0) < 1e-4, f"Non-unit quaternion in {path}: {norm}"

    return {
        "file": path.name,
        "joints": len(joint_names),
        "channels": len(anim["channels"]),
        "keyframes": t_acc["count"],
        "durationSec": round(times[-1], 4),
        "inPlaceRoot": True,
        "bytes": path.stat().st_size,
        "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
    }


def render_all(root: Path, exports: Path, char_spec_path: Path):
    spec = json.loads((root / "animations_spec.json").read_text(encoding="utf-8"))
    char_spec = json.loads(char_spec_path.read_text(encoding="utf-8"))
    exports.mkdir(parents=True, exist_ok=True)
    report = []
    for clip in spec["clips"]:
        doc = build_anim_gltf(char_spec["skeleton"], clip, spec["fps"])
        out = exports / f"{clip['name']}.gltf"
        out.write_text(json.dumps(doc, indent=2) + "\n", encoding="utf-8")
        info = inspect_anim_gltf(out)
        info["contactFrame"] = clip["contactFrame"]
        info["trigger"] = clip["trigger"]
        report.append(info)
    return report


def verify_against_baseline(exports: Path, baseline_path: Path, strict_sha: bool):
    expected = json.loads(baseline_path.read_text(encoding="utf-8"))
    errors = []
    for item in expected:
        p = exports / item["file"]
        if not p.is_file():
            errors.append(f"Missing {item['file']}")
            continue
        actual = inspect_anim_gltf(p)
        for k in ("joints", "channels", "keyframes", "durationSec", "inPlaceRoot", "bytes"):
            if actual[k] != item[k]:
                errors.append(f"{item['file']} {k}: actual={actual[k]} != baseline={item[k]}")
        if strict_sha and actual["sha256"] != item["sha256"]:
            errors.append(f"{item['file']} sha256 mismatch")
    if errors:
        print("FAIL Animation verification:\n" + "\n".join(errors), file=sys.stderr)
        return 1
    mode = "strict SHA-256 + quaternion/root" if strict_sha else "quaternion/root + duration"
    print(f"PASS verified {len(expected)} glTF 2.0 shared-skeleton animations ({mode})")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--render", action="store_true")
    group.add_argument("--write-baseline", action="store_true")
    group.add_argument("--verify", action="store_true")
    parser.add_argument("--strict-sha", action="store_true")
    parser.add_argument("--out-dir", type=Path, default=None)
    parser.add_argument("--skeleton-spec", type=Path, default=None)
    args = parser.parse_args()

    root = Path(__file__).resolve().parent
    exports = args.out_dir or (root / "Exports")
    baseline = root / "animations_verification.json"
    char_spec = args.skeleton_spec or (root.parent / "Characters" / "character_rig_spec.json")

    if args.verify:
        return verify_against_baseline(exports, baseline, args.strict_sha)
    report = render_all(root, exports, char_spec)
    if args.write_baseline:
        baseline.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(f"PASS rendered {len(report)} glTF 2.0 animations and updated {baseline.name}")
    else:
        print(f"PASS rendered {len(report)} glTF 2.0 animations in {exports} (baseline untouched)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
