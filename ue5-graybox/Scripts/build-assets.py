#!/usr/bin/env python3
"""Unified build & verification runner for all Folded Feather UE5 graybox asset pipelines."""

import argparse
from pathlib import Path
import subprocess
import sys


def steps_for(project_dir: Path, scope: str):
    audio = [
        ("SFX (19 WAVs)", project_dir / "Audio/SFX/render_sfx.py", []),
        ("BGM + Stems + 3x Audition (20 WAVs)", project_dir / "Audio/BGM/render_bgm.py", ["--stems", "--audition-3x"]),
    ]
    art = [
        ("Court & Gear (6 OBJ + MTL)", project_dir / "Art/CourtAndGear/build_court_gear.py", []),
        ("Characters (3 glTF 2.0 Rigs)", project_dir / "Art/Characters/build_characters.py", []),
        ("Animations (8 glTF 2.0 Clips)", project_dir / "Art/Animations/build_animations.py", []),
    ]
    if scope == "audio":
        return audio
    if scope == "art":
        return art
    return audio + art


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--render", action="store_true", help="Render all asset exports (default)")
    mode.add_argument("--verify", action="store_true", help="Independently verify existing exports against baselines")
    parser.add_argument("--strict-sha", action="store_true", help="Require exact SHA-256 match during --verify")
    parser.add_argument("--only", choices=("all", "audio", "art"), default="all", help="Subset of pipelines to run")
    args = parser.parse_args()

    project_dir = Path(__file__).resolve().parents[1]
    selected = steps_for(project_dir, args.only)
    action_flag = "--verify" if args.verify else "--render"

    for label, script, extra in selected:
        if not script.is_file():
            print(f"FAIL {label}: missing {script.relative_to(project_dir)}", file=sys.stderr)
            return 1
        cmd = [sys.executable, str(script), action_flag]
        if args.verify:
            if args.strict_sha:
                cmd.append("--strict-sha")
        else:
            cmd.extend(extra)
        print(f"==> [{action_flag}] {label}", flush=True)
        res = subprocess.run(cmd)
        if res.returncode != 0:
            print(f"FAIL {label} exited with {res.returncode}", file=sys.stderr)
            return res.returncode

    print(f"PASS build-assets ({action_flag}, scope={args.only})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
