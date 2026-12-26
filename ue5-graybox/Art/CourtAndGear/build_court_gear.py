#!/usr/bin/env python3
"""Deterministic UE5-centimeter OBJ+MTL 3D mesh generator and geometry verifier for Issue #9."""

import argparse
import hashlib
import json
import math
from pathlib import Path
import sys

TWO_PI = 2.0 * math.pi


class MeshBuilder:
    def __init__(self, name: str, mtllib: str = "CourtAndGear.mtl"):
        self.name = name
        self.mtllib = mtllib
        self.verts = []
        self.norms = []
        self.uvs = []
        self.groups = []

    def _add_tri(self, tris, p0, p1, p2, uv0=(0, 0), uv1=(1, 0), uv2=(1, 1)):
        ux, uy, uz = p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]
        vx, vy, vz = p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]
        nx = uy * vz - uz * vy
        ny = uz * vx - ux * vz
        nz = ux * vy - uy * vx
        mag = math.sqrt(nx * nx + ny * ny + nz * nz)
        if mag < 1e-12:
            return
        nx /= mag; ny /= mag; nz /= mag
        v0 = len(self.verts) + 1; self.verts.append(p0)
        v1 = len(self.verts) + 1; self.verts.append(p1)
        v2 = len(self.verts) + 1; self.verts.append(p2)
        t0 = len(self.uvs) + 1; self.uvs.append(uv0)
        t1 = len(self.uvs) + 1; self.uvs.append(uv1)
        t2 = len(self.uvs) + 1; self.uvs.append(uv2)
        n0 = len(self.norms) + 1; self.norms.append((nx, ny, nz))
        tris.append(((v0, t0, n0), (v1, t1, n0), (v2, t2, n0)))

    def _add_quad(self, tris, p0, p1, p2, p3, u_scale=1.0, v_scale=1.0):
        self._add_tri(tris, p0, p1, p2, (0, 0), (u_scale, 0), (u_scale, v_scale))
        self._add_tri(tris, p0, p2, p3, (0, 0), (u_scale, v_scale), (0, v_scale))

    def add_box(self, group: str, mat: str, cx: float, cy: float, cz: float, sx: float, sy: float, sz: float):
        hx, hy, hz = sx * 0.5, sy * 0.5, sz * 0.5
        x0, x1 = cx - hx, cx + hx
        y0, y1 = cy - hy, cy + hy
        z0, z1 = cz - hz, cz + hz
        tris = []
        self._add_quad(tris, (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1))
        self._add_quad(tris, (x0, y1, z0), (x1, y1, z0), (x1, y0, z0), (x0, y0, z0))
        self._add_quad(tris, (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1))
        self._add_quad(tris, (x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1))
        self._add_quad(tris, (x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1))
        self._add_quad(tris, (x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1))
        self.groups.append((group, mat, tris))

    def add_cylinder(self, group: str, mat: str, cx: float, cy: float, z0: float, z1: float, r0: float, r1: float, segs: int = 16):
        tris = []
        for i in range(segs):
            a0 = TWO_PI * i / segs
            a1 = TWO_PI * (i + 1) / segs
            c0, s0 = math.cos(a0), math.sin(a0)
            c1, s1 = math.cos(a1), math.sin(a1)
            p00 = (cx + r0 * c0, cy + r0 * s0, z0)
            p10 = (cx + r0 * c1, cy + r0 * s1, z0)
            p11 = (cx + r1 * c1, cy + r1 * s1, z1)
            p01 = (cx + r1 * c0, cy + r1 * s0, z1)
            self._add_quad(tris, p00, p10, p11, p01)
            self._add_tri(tris, (cx, cy, z1), p01, p11)
            self._add_tri(tris, (cx, cy, z0), p10, p00)
        self.groups.append((group, mat, tris))

    def add_sphere(self, group: str, mat: str, cx: float, cy: float, cz: float, r: float, rings: int = 10, segs: int = 16):
        tris = []
        for i in range(rings):
            phi0 = math.pi * i / rings
            phi1 = math.pi * (i + 1) / rings
            z0, rr0 = cz + r * math.cos(phi0), r * math.sin(phi0)
            z1, rr1 = cz + r * math.cos(phi1), r * math.sin(phi1)
            for j in range(segs):
                th0 = TWO_PI * j / segs
                th1 = TWO_PI * (j + 1) / segs
                p00 = (cx + rr0 * math.cos(th0), cy + rr0 * math.sin(th0), z0)
                p01 = (cx + rr0 * math.cos(th1), cy + rr0 * math.sin(th1), z0)
                p10 = (cx + rr1 * math.cos(th0), cy + rr1 * math.sin(th0), z1)
                p11 = (cx + rr1 * math.cos(th1), cy + rr1 * math.sin(th1), z1)
                if i > 0:
                    self._add_tri(tris, p00, p10, p01)
                if i < rings - 1:
                    self._add_tri(tris, p01, p10, p11)
        self.groups.append((group, mat, tris))

    def add_oval_torus_yz(self, group: str, mat: str, cz: float, ry: float, rz: float, tube_r: float, major_segs: int = 24, minor_segs: int = 8):
        tris = []
        ring_pts = []
        for i in range(major_segs):
            a = TWO_PI * i / major_segs
            cy = ry * math.cos(a)
            cz_p = cz + rz * math.sin(a)
            ny, nz = math.cos(a) / ry, math.sin(a) / rz
            nm = math.hypot(ny, nz)
            ny /= nm; nz /= nm
            loop = []
            for j in range(minor_segs):
                b = TWO_PI * j / minor_segs
                px = tube_r * math.sin(b)
                py = cy + tube_r * math.cos(b) * ny
                pz = cz_p + tube_r * math.cos(b) * nz
                loop.append((px, py, pz))
            ring_pts.append(loop)
        for i in range(major_segs):
            l0 = ring_pts[i]
            l1 = ring_pts[(i + 1) % major_segs]
            for j in range(minor_segs):
                jn = (j + 1) % minor_segs
                self._add_quad(tris, l0[j], l1[j], l1[jn], l0[jn])
        self.groups.append((group, mat, tris))

    def to_obj(self) -> str:
        lines = [
            f"# {self.name} - UE5 centimeters (Origin & axes per court_gear_spec.json)",
            f"mtllib {self.mtllib}",
            f"o {self.name}",
        ]
        for x, y, z in self.verts:
            lines.append(f"v {x:.4f} {y:.4f} {z:.4f}")
        for u, v in self.uvs:
            lines.append(f"vt {u:.4f} {v:.4f}")
        for nx, ny, nz in self.norms:
            lines.append(f"vn {nx:.5f} {ny:.5f} {nz:.5f}")
        for gname, mat, tris in self.groups:
            lines.append(f"g {gname}")
            lines.append(f"usemtl {mat}")
            for (v0, t0, n0), (v1, t1, n1), (v2, t2, n2) in tris:
                lines.append(f"f {v0}/{t0}/{n0} {v1}/{t1}/{n1} {v2}/{t2}/{n2}")
        return "\n".join(lines) + "\n"


def build_mtl(spec) -> str:
    lines = ["# Folded Feather Court & Gear Material Library (aligned with VisualBaseline.json)"]
    for name, m in spec["materials"].items():
        r, g, b = m["kd"]
        lines += [
            f"newmtl {name}",
            f"Kd {r:.4f} {g:.4f} {b:.4f}",
            f"Pr {m['roughness']:.3f}",
            f"Pm {m['metallic']:.3f}",
            "d 1.000",
            "",
        ]
    return "\n".join(lines)


def net_height(c, y):
    return c["netCentre"] + (c["netPost"] - c["netCentre"]) * min(1.0, abs(y) / c["netWidth"])


def build_court_floor(spec) -> MeshBuilder:
    c = spec["court"]
    L, W, S, lw, lh = c["halfLength"], c["halfWidth"], c["serviceLine"], c["lineWidth"], c["lineHeight"]
    mb = MeshBuilder("SM_CourtFloor")
    mb.add_box("Surround", "M_Surround", 0, 0, c["surroundDropZ"] - c["surroundThickness"] * 0.5,
               2 * L + 2 * c["surroundMarginX"], 2 * W + 2 * c["surroundMarginY"], c["surroundThickness"])
    mb.add_box("CourtNear", "M_CourtNear", -L * 0.5, 0, -c["floorThickness"] * 0.5, L, 2 * W, c["floorThickness"])
    mb.add_box("CourtFar", "M_CourtFar", L * 0.5, 0, -c["floorThickness"] * 0.5, L, 2 * W, c["floorThickness"])
    for sign, tag in ((-1.0, "Near"), (1.0, "Far")):
        mb.add_box(f"Baseline_{tag}", "M_CourtLine", sign * L, 0, lh * 0.5, lw, 2 * W + lw, lh)
        mb.add_box(f"ShortService_{tag}", "M_CourtLine", sign * S, 0, lh * 0.5, lw, 2 * W, lh)
        mb.add_box(f"Sideline_{tag}", "M_CourtLine", 0, sign * W, lh * 0.5, 2 * L, lw, lh)
        mb.add_box(f"CenterService_{tag}", "M_CourtLine", sign * (S + L) * 0.5, 0, lh * 0.5, L - S, lw, lh)
    return mb


def build_court_net(spec) -> MeshBuilder:
    c = spec["court"]
    N, tape_h, drop_h = c["netWidth"], c["tapeBand"], c["netDropHeight"]
    mb = MeshBuilder("SM_CourtNet")
    mb.add_cylinder("NetPost_Left", "M_NetPost", 0, -N, 0.0, c["netPost"], c["postRadius"], c["postRadius"], segs=12)
    mb.add_cylinder("NetPost_Right", "M_NetPost", 0, N, 0.0, c["netPost"], c["postRadius"], c["postRadius"], segs=12)
    segs = 20
    for i in range(segs):
        y0 = -N + (2 * N * i / segs)
        y1 = -N + (2 * N * (i + 1) / segs)
        ym = 0.5 * (y0 + y1)
        top = net_height(c, ym)
        seg_w = (y1 - y0) + 0.1
        mb.add_box(f"NetTape_{i:02d}", "M_NetTape", 0, ym, top - tape_h * 0.5, 2.2, seg_w, tape_h)
        mb.add_box(f"NetMesh_{i:02d}", "M_NetMesh", 0, ym, top - tape_h - (drop_h - tape_h) * 0.5, 0.8, seg_w, drop_h - tape_h)
    return mb


def build_racket_handle(spec) -> MeshBuilder:
    r = spec["racket"]
    mb = MeshBuilder("SM_RacketHandle")
    z_bot = r["handleCenterZ"] - r["handleLength"] * 0.5
    z_grip_top = z_bot + r["gripLength"]
    z_top = r["handleCenterZ"] + r["handleLength"] * 0.5
    mb.add_cylinder("RacketGrip", "M_RacketGrip", 0, 0, z_bot, z_grip_top, r["gripRadius"], r["gripRadius"] * 0.92, segs=8)
    mb.add_cylinder("RacketShaft", "M_RacketShaft", 0, 0, z_grip_top, z_top, r["shaftRadius"] * 1.35, r["shaftRadius"], segs=10)
    return mb


def build_racket_head(spec) -> MeshBuilder:
    r = spec["racket"]
    mb = MeshBuilder("SM_RacketHead")
    mb.add_oval_torus_yz("RacketFrame", "M_RacketFrame", r["headCenterZ"], r["headRadiusY"], r["headRadiusZ"], r["frameTubeRadius"], major_segs=24, minor_segs=8)
    segs = 24
    tris = []
    cz, ry, rz = r["headCenterZ"], r["headRadiusY"] - 0.5, r["headRadiusZ"] - 0.5
    for i in range(segs):
        a0, a1 = TWO_PI * i / segs, TWO_PI * (i + 1) / segs
        p0 = (0.15, ry * math.cos(a0), cz + rz * math.sin(a0))
        p1 = (0.15, ry * math.cos(a1), cz + rz * math.sin(a1))
        mb._add_tri(tris, (0.15, 0.0, cz), p0, p1)
        q0 = (-0.15, ry * math.cos(a0), cz + rz * math.sin(a0))
        q1 = (-0.15, ry * math.cos(a1), cz + rz * math.sin(a1))
        mb._add_tri(tris, (-0.15, 0.0, cz), q1, q0)
    mb.groups.append(("RacketStrings", "M_RacketStrings", tris))
    return mb


def build_shuttle_cork(spec) -> MeshBuilder:
    s = spec["shuttle"]
    mb = MeshBuilder("SM_Shuttle_Cork")
    mb.add_sphere("Cork", "M_ShuttleCork", 0.0, 0.0, 0.0, s["corkRadius"], rings=10, segs=16)
    return mb


def build_shuttle_skirt(spec) -> MeshBuilder:
    s = spec["shuttle"]
    mb = MeshBuilder("SM_Shuttle_Skirt")
    mb.add_cylinder("SkirtCone", "M_ShuttleSkirt", 0.0, 0.0, s["skirtBottomZ"], s["skirtTopZ"],
                    s["skirtBottomRadius"], s["skirtTopRadius"], segs=s["featherCount"])
    return mb


def inspect_obj(path: Path):
    text = path.read_text(encoding="utf-8")
    verts = []
    faces = 0
    materials = []
    for line in text.splitlines():
        if line.startswith("v "):
            _, x, y, z = line.split()
            fx, fy, fz = float(x), float(y), float(z)
            assert math.isfinite(fx) and math.isfinite(fy) and math.isfinite(fz), f"Non-finite vertex in {path}"
            verts.append((fx, fy, fz))
        elif line.startswith("f "):
            faces += 1
        elif line.startswith("usemtl "):
            m = line.split()[1]
            if m not in materials:
                materials.append(m)
    assert verts and faces > 0, f"Empty mesh: {path}"
    xs = [v[0] for v in verts]; ys = [v[1] for v in verts]; zs = [v[2] for v in verts]
    return {
        "file": path.name,
        "vertices": len(verts),
        "triangles": faces,
        "materials": materials,
        "bboxMinCm": [round(min(xs), 3), round(min(ys), 3), round(min(zs), 3)],
        "bboxMaxCm": [round(max(xs), 3), round(max(ys), 3), round(max(zs), 3)],
        "bytes": path.stat().st_size,
        "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
    }


def render_all(root: Path, exports: Path):
    spec = json.loads((root / "court_gear_spec.json").read_text(encoding="utf-8"))
    exports.mkdir(parents=True, exist_ok=True)
    mtl_path = exports / "CourtAndGear.mtl"
    mtl_path.write_text(build_mtl(spec), encoding="utf-8")

    builders = [
        ("SM_CourtFloor.obj", build_court_floor(spec)),
        ("SM_CourtNet.obj", build_court_net(spec)),
        ("SM_RacketHandle.obj", build_racket_handle(spec)),
        ("SM_RacketHead.obj", build_racket_head(spec)),
        ("SM_Shuttle_Cork.obj", build_shuttle_cork(spec)),
        ("SM_Shuttle_Skirt.obj", build_shuttle_skirt(spec)),
    ]
    report = {
        "mtl": {"file": mtl_path.name, "bytes": mtl_path.stat().st_size, "sha256": hashlib.sha256(mtl_path.read_bytes()).hexdigest()},
        "meshes": [],
    }
    for fname, mb in builders:
        out = exports / fname
        out.write_text(mb.to_obj(), encoding="utf-8")
        report["meshes"].append(inspect_obj(out))

    by_name = {m["file"]: m for m in report["meshes"]}
    net = by_name["SM_CourtNet.obj"]
    assert abs(net["bboxMaxCm"][2] - 155.0) < 0.05, f"Net post height mismatch: {net['bboxMaxCm'][2]}"
    assert abs(net["bboxMaxCm"][1] - 309.5) < 0.5, f"Net half-width mismatch: {net['bboxMaxCm'][1]}"
    cork = by_name["SM_Shuttle_Cork.obj"]
    assert abs(cork["bboxMaxCm"][2] - 3.3) < 0.05 and abs(cork["bboxMinCm"][2] + 3.3) < 0.05, "Cork radius != 3.3 cm"
    skirt = by_name["SM_Shuttle_Skirt.obj"]
    assert skirt["bboxMaxCm"][2] < 0.0, "Shuttle skirt must trail behind cork along -Z so +Z is flight forward"
    return report


def verify_against_baseline(exports: Path, baseline_path: Path, strict_sha: bool):
    expected = json.loads(baseline_path.read_text(encoding="utf-8"))
    errors = []
    mtl_path = exports / expected["mtl"]["file"]
    if not mtl_path.is_file():
        errors.append("Missing CourtAndGear.mtl")
    elif strict_sha and hashlib.sha256(mtl_path.read_bytes()).hexdigest() != expected["mtl"]["sha256"]:
        errors.append("CourtAndGear.mtl sha256 mismatch")
    for item in expected["meshes"]:
        p = exports / item["file"]
        if not p.is_file():
            errors.append(f"Missing mesh: {item['file']}")
            continue
        actual = inspect_obj(p)
        for k in ("vertices", "triangles", "materials", "bboxMinCm", "bboxMaxCm", "bytes"):
            if actual[k] != item[k]:
                errors.append(f"{item['file']} {k}: actual={actual[k]} != baseline={item[k]}")
        if strict_sha and actual["sha256"] != item["sha256"]:
            errors.append(f"{item['file']} sha256 mismatch")
    if errors:
        print("FAIL Court & Gear mesh verification:\n" + "\n".join(errors), file=sys.stderr)
        return 1
    mode = "strict SHA-256 + geometry" if strict_sha else "geometry + bbox"
    print(f"PASS verified {len(expected['meshes'])} UE5 OBJ meshes + MTL ({mode})")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--render", action="store_true", help="Generate OBJ+MTL meshes only (default)")
    group.add_argument("--write-baseline", action="store_true", help="Generate meshes and update court_gear_verification.json")
    group.add_argument("--verify", action="store_true", help="Independently verify Exports/ against court_gear_verification.json")
    parser.add_argument("--strict-sha", action="store_true", help="Require exact SHA-256 match during --verify")
    parser.add_argument("--out-dir", type=Path, default=None, help="Override Exports directory")
    args = parser.parse_args()

    root = Path(__file__).resolve().parent
    exports = args.out_dir or (root / "Exports")
    baseline = root / "court_gear_verification.json"

    if args.verify:
        return verify_against_baseline(exports, baseline, args.strict_sha)
    report = render_all(root, exports)
    if args.write_baseline:
        baseline.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(f"PASS rendered {len(report['meshes'])} OBJ meshes + MTL and updated {baseline.name}")
    else:
        print(f"PASS rendered {len(report['meshes'])} OBJ meshes + MTL in {exports} (baseline untouched)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
