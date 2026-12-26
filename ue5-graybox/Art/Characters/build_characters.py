#!/usr/bin/env python3
"""Deterministic glTF 2.0 skinned SkeletalMesh generator & strict validator for Issue #4."""

import argparse
import base64
import hashlib
import json
import math
from pathlib import Path
import struct
import sys


class SkinnedMeshCollector:
    def __init__(self):
        self.primitives = {}

    def _bucket(self, mat_idx: int):
        if mat_idx not in self.primitives:
            self.primitives[mat_idx] = {"pos": [], "norm": [], "joints": [], "weights": [], "idx": []}
        return self.primitives[mat_idx]

    def add_box(self, mat_idx: int, joint_idx: int, cx: float, cy: float, cz: float, sx: float, sy: float, sz: float):
        b = self._bucket(mat_idx)
        hx, hy, hz = sx * 0.5, sy * 0.5, sz * 0.5
        x0, x1, y0, y1, z0, z1 = cx - hx, cx + hx, cy - hy, cy + hy, cz - hz, cz + hz
        faces = [
            ((x0, y1, z0), (x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (0, 1, 0)),
            ((x0, y0, z1), (x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (0, -1, 0)),
            ((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), (0, 0, 1)),
            ((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0), (0, 0, -1)),
            ((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (1, 0, 0)),
            ((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0), (-1, 0, 0)),
        ]
        for p0, p1, p2, p3, nrm in faces:
            base = len(b["pos"])
            for p in (p0, p1, p2, p3):
                b["pos"].append(p)
                b["norm"].append(nrm)
                b["joints"].append((joint_idx, 0, 0, 0))
                b["weights"].append((1.0, 0.0, 0.0, 0.0))
            b["idx"].extend([base, base + 1, base + 2, base, base + 2, base + 3])


def build_character_gltf(spec, char_cfg):
    hs = char_cfg["heightScale"]
    ss = char_cfg["shoulderScale"]
    skel = spec["skeleton"]
    joint_pos = [(j["pos"][0] * ss, j["pos"][1] * hs, j["pos"][2] * hs) for j in skel]
    idx_by_name = {j["name"]: i for i, j in enumerate(skel)}

    col = SkinnedMeshCollector()
    col.add_box(1, idx_by_name["pelvis"], 0.0, 0.90 * hs, 0.0, 0.30 * ss, 0.16 * hs, 0.20)
    col.add_box(1, idx_by_name["thigh_l"], 0.11 * ss, 0.67 * hs, 0.0, 0.12 * ss, 0.42 * hs, 0.13)
    col.add_box(1, idx_by_name["shin_l"],  0.12 * ss, 0.23 * hs, 0.0, 0.10 * ss, 0.46 * hs, 0.11)
    col.add_box(1, idx_by_name["thigh_r"], -0.11 * ss, 0.67 * hs, 0.0, 0.12 * ss, 0.42 * hs, 0.13)
    col.add_box(1, idx_by_name["shin_r"],  -0.12 * ss, 0.23 * hs, 0.0, 0.10 * ss, 0.46 * hs, 0.11)

    col.add_box(0, idx_by_name["spine"], 0.0, 1.12 * hs, 0.0, 0.30 * ss, 0.26 * hs, 0.20)
    col.add_box(0, idx_by_name["chest"], 0.0, 1.36 * hs, 0.0, 0.40 * ss, 0.24 * hs, 0.24)
    col.add_box(2, idx_by_name["neck"],  0.0, 1.50 * hs, 0.0, 0.11, 0.10 * hs, 0.11)
    col.add_box(2, idx_by_name["head"],  0.0, 1.66 * hs, 0.0, 0.21, 0.24 * hs, 0.22)

    col.add_box(0, idx_by_name["upperarm_l"], 0.26 * ss, 1.30 * hs, 0.02, 0.11, 0.26 * hs, 0.11)
    col.add_box(2, idx_by_name["forearm_l"],  0.34 * ss, 1.07 * hs, 0.08, 0.09, 0.24 * hs, 0.09)
    col.add_box(2, idx_by_name["hand_l"],     0.36 * ss, 0.94 * hs, 0.12, 0.08, 0.09, 0.10)
    col.add_box(0, idx_by_name["upperarm_r"], -0.26 * ss, 1.30 * hs, 0.05, 0.11, 0.26 * hs, 0.11)
    col.add_box(2, idx_by_name["forearm_r"],  -0.36 * ss, 1.13 * hs, 0.22, 0.09, 0.22 * hs, 0.12)
    col.add_box(2, idx_by_name["hand_r"],     -0.39 * ss, 1.08 * hs, 0.34, 0.09, 0.09, 0.11)

    style = char_cfg["silhouetteStyle"]
    if style == "slim_windblade":
        col.add_box(1, idx_by_name["chest"], 0.0, 1.44 * hs, -0.14, 0.34, 0.10, 0.08)
    elif style == "angular_guard":
        col.add_box(1, idx_by_name["upperarm_l"],  0.29 * ss, 1.43 * hs, 0.0, 0.16, 0.12, 0.18)
        col.add_box(1, idx_by_name["upperarm_r"], -0.29 * ss, 1.43 * hs, 0.0, 0.16, 0.12, 0.18)
    elif style == "winged_crown_boss":
        col.add_box(1, idx_by_name["head"], 0.0, 1.83 * hs, 0.0, 0.18, 0.14, 0.18)
        col.add_box(1, idx_by_name["chest"],  0.34 * ss, 1.46 * hs, 0.0, 0.22, 0.16, 0.26)
        col.add_box(1, idx_by_name["chest"], -0.34 * ss, 1.46 * hs, 0.0, 0.22, 0.16, 0.26)
        col.add_box(3, idx_by_name["chest"],  0.38 * ss, 1.56 * hs, -0.18, 0.42, 0.28, 0.05)
        col.add_box(3, idx_by_name["chest"], -0.38 * ss, 1.56 * hs, -0.18, 0.42, 0.28, 0.05)

    buf = bytearray()
    buffer_views = []
    accessors = []

    def append_view(raw_bytes: bytes, target=None):
        while len(buf) % 4 != 0:
            buf.append(0)
        offset = len(buf)
        buf.extend(raw_bytes)
        bv = {"buffer": 0, "byteOffset": offset, "byteLength": len(raw_bytes)}
        if target is not None:
            bv["target"] = target
        buffer_views.append(bv)
        return len(buffer_views) - 1

    ibm_bytes = bytearray()
    for x, y, z in joint_pos:
        ibm_bytes.extend(struct.pack("<16f", 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -x, -y, -z, 1))
    ibm_bv = append_view(bytes(ibm_bytes))
    accessors.append({"bufferView": ibm_bv, "componentType": 5126, "count": len(skel), "type": "MAT4"})
    ibm_acc = len(accessors) - 1

    gltf_prims = []
    for mat_idx in sorted(col.primitives.keys()):
        p = col.primitives[mat_idx]
        n_v = len(p["pos"])
        pos_b = b"".join(struct.pack("<3f", *v) for v in p["pos"])
        nrm_b = b"".join(struct.pack("<3f", *v) for v in p["norm"])
        jnt_b = b"".join(struct.pack("<4H", *v) for v in p["joints"])
        wgt_b = b"".join(struct.pack("<4f", *v) for v in p["weights"])
        idx_b = struct.pack(f"<{len(p['idx'])}H", *p["idx"])

        pos_min = [min(v[k] for v in p["pos"]) for k in range(3)]
        pos_max = [max(v[k] for v in p["pos"]) for k in range(3)]

        bv_pos = append_view(pos_b, 34962)
        bv_nrm = append_view(nrm_b, 34962)
        bv_jnt = append_view(jnt_b, 34962)
        bv_wgt = append_view(wgt_b, 34962)
        bv_idx = append_view(idx_b, 34963)

        acc_pos = len(accessors); accessors.append({"bufferView": bv_pos, "componentType": 5126, "count": n_v, "type": "VEC3", "min": pos_min, "max": pos_max})
        acc_nrm = len(accessors); accessors.append({"bufferView": bv_nrm, "componentType": 5126, "count": n_v, "type": "VEC3"})
        acc_jnt = len(accessors); accessors.append({"bufferView": bv_jnt, "componentType": 5123, "count": n_v, "type": "VEC4"})
        acc_wgt = len(accessors); accessors.append({"bufferView": bv_wgt, "componentType": 5126, "count": n_v, "type": "VEC4"})
        acc_idx = len(accessors); accessors.append({"bufferView": bv_idx, "componentType": 5123, "count": len(p["idx"]), "type": "SCALAR"})

        gltf_prims.append({
            "attributes": {"POSITION": acc_pos, "NORMAL": acc_nrm, "JOINTS_0": acc_jnt, "WEIGHTS_0": acc_wgt},
            "indices": acc_idx,
            "material": mat_idx,
        })

    nodes = []
    children_map = {i: [] for i in range(len(skel))}
    for i, j in enumerate(skel):
        if j["parent"] >= 0:
            children_map[j["parent"]].append(i)
    for i, j in enumerate(skel):
        px, py, pz = joint_pos[i]
        if j["parent"] >= 0:
            par_x, par_y, par_z = joint_pos[j["parent"]]
            rel = [round(px - par_x, 6), round(py - par_y, 6), round(pz - par_z, 6)]
        else:
            rel = [round(px, 6), round(py, 6), round(pz, 6)]
        node = {"name": j["name"], "translation": rel}
        if children_map[i]:
            node["children"] = children_map[i]
        nodes.append(node)

    mesh_node_idx = len(nodes)
    nodes.append({"name": char_cfg["id"], "mesh": 0, "skin": 0})

    materials = [
        {"name": f"M_{char_cfg['id']}_Primary", "pbrMetallicRoughness": {"baseColorFactor": char_cfg["primaryColor"], "metallicFactor": char_cfg["metallic"], "roughnessFactor": char_cfg["roughness"]}},
        {"name": f"M_{char_cfg['id']}_Accent",  "pbrMetallicRoughness": {"baseColorFactor": char_cfg["accentColor"],  "metallicFactor": 0.15, "roughnessFactor": 0.60}},
        {"name": f"M_{char_cfg['id']}_Skin",    "pbrMetallicRoughness": {"baseColorFactor": char_cfg["skinColor"],    "metallicFactor": 0.0,  "roughnessFactor": 0.72}},
    ]
    if "phase2Emissive" in char_cfg:
        materials.append({
            "name": "M_TowerKeeper_Phase2Wing",
            "pbrMetallicRoughness": {"baseColorFactor": [1.0, 0.23, 0.19, 1.0], "metallicFactor": 0.35, "roughnessFactor": 0.35},
            "emissiveFactor": char_cfg["phase2Emissive"],
        })

    uri = "data:application/octet-stream;base64," + base64.b64encode(bytes(buf)).decode("ascii")
    return {
        "asset": {"version": "2.0", "generator": "FoldedFeather build_characters.py (Issue #4)"},
        "scene": 0,
        "scenes": [{"name": char_cfg["id"], "nodes": [0, mesh_node_idx]}],
        "nodes": nodes,
        "meshes": [{"name": char_cfg["id"], "primitives": gltf_prims}],
        "skins": [{"name": "FeatherHumanoidSkeleton", "skeleton": 0, "inverseBindMatrices": ibm_acc, "joints": list(range(len(skel)))}],
        "materials": materials,
        "accessors": accessors,
        "bufferViews": buffer_views,
        "buffers": [{"byteLength": len(buf), "uri": uri}],
    }


def inspect_gltf(path: Path):
    doc = json.loads(path.read_text(encoding="utf-8"))
    assert doc["asset"]["version"] == "2.0"
    assert len(doc["skins"]) == 1
    joints = doc["skins"][0]["joints"]
    joint_names = [doc["nodes"][j]["name"] for j in joints]
    assert "root" in joint_names and "hand_r_socket" in joint_names, f"Missing required bones in {path}"
    total_v = total_t = 0
    mins = [1e9, 1e9, 1e9]; maxs = [-1e9, -1e9, -1e9]
    for prim in doc["meshes"][0]["primitives"]:
        acc_p = doc["accessors"][prim["attributes"]["POSITION"]]
        acc_i = doc["accessors"][prim["indices"]]
        total_v += acc_p["count"]
        total_t += acc_i["count"] // 3
        for k in range(3):
            mins[k] = min(mins[k], acc_p["min"][k])
            maxs[k] = max(maxs[k], acc_p["max"][k])
    assert abs(mins[1]) < 0.01, f"Feet not at ground origin in {path}: minY={mins[1]}"
    return {
        "file": path.name,
        "joints": len(joints),
        "hasHandRSocket": "hand_r_socket" in joint_names,
        "vertices": total_v,
        "triangles": total_t,
        "materials": [m["name"] for m in doc["materials"]],
        "heightMeters": round(maxs[1] - mins[1], 4),
        "widthMeters": round(maxs[0] - mins[0], 4),
        "bytes": path.stat().st_size,
        "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
    }


def render_all(root: Path, exports: Path):
    spec = json.loads((root / "character_rig_spec.json").read_text(encoding="utf-8"))
    exports.mkdir(parents=True, exist_ok=True)
    report = []
    for char_cfg in spec["characters"]:
        doc = build_character_gltf(spec, char_cfg)
        out = exports / f"{char_cfg['id']}.gltf"
        out.write_text(json.dumps(doc, indent=2) + "\n", encoding="utf-8")
        report.append(inspect_gltf(out))
    by_f = {r["file"]: r for r in report}
    assert by_f["SK_TowerKeeper.gltf"]["heightMeters"] > by_f["SK_Challenger.gltf"]["heightMeters"] > by_f["SK_Player.gltf"]["heightMeters"]
    return report


def verify_against_baseline(exports: Path, baseline_path: Path, strict_sha: bool):
    expected = json.loads(baseline_path.read_text(encoding="utf-8"))
    errors = []
    for item in expected:
        p = exports / item["file"]
        if not p.is_file():
            errors.append(f"Missing {item['file']}")
            continue
        actual = inspect_gltf(p)
        for k in ("joints", "hasHandRSocket", "vertices", "triangles", "materials", "heightMeters", "widthMeters", "bytes"):
            if actual[k] != item[k]:
                errors.append(f"{item['file']} {k}: actual={actual[k]} != baseline={item[k]}")
        if strict_sha and actual["sha256"] != item["sha256"]:
            errors.append(f"{item['file']} sha256 mismatch")
    if errors:
        print("FAIL Character rig verification:\n" + "\n".join(errors), file=sys.stderr)
        return 1
    mode = "strict SHA-256 + glTF skinning" if strict_sha else "glTF skinning + silhouette"
    print(f"PASS verified {len(expected)} glTF 2.0 skinned character rigs ({mode})")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--render", action="store_true")
    group.add_argument("--write-baseline", action="store_true")
    group.add_argument("--verify", action="store_true")
    parser.add_argument("--strict-sha", action="store_true")
    parser.add_argument("--out-dir", type=Path, default=None)
    args = parser.parse_args()

    root = Path(__file__).resolve().parent
    exports = args.out_dir or (root / "Exports")
    baseline = root / "characters_verification.json"

    if args.verify:
        return verify_against_baseline(exports, baseline, args.strict_sha)
    report = render_all(root, exports)
    if args.write_baseline:
        baseline.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(f"PASS rendered {len(report)} glTF 2.0 character rigs and updated {baseline.name}")
    else:
        print(f"PASS rendered {len(report)} glTF 2.0 character rigs in {exports} (baseline untouched)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
