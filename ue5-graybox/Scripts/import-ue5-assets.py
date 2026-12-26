#!/usr/bin/env python3
"""UE 5.6 Editor Python batch importer (with offline --dry-run manifest verifier)."""

import argparse
import json
from pathlib import Path
import sys


def build_manifest(project_dir: Path, scope: str):
    entries = []
    if scope in ("all", "art"):
        court_dir = project_dir / "Art/CourtAndGear/Exports"
        for name in (
            "SM_CourtFloor.obj", "SM_CourtNet.obj", "SM_RacketHandle.obj",
            "SM_RacketHead.obj", "SM_Shuttle_Cork.obj", "SM_Shuttle_Skirt.obj",
        ):
            entries.append({"group": "art", "kind": "static_mesh", "source": court_dir / name, "dest": "/Game/Art/CourtAndGear"})

        char_dir = project_dir / "Art/Characters/Exports"
        for name in ("SK_Player.gltf", "SK_Challenger.gltf", "SK_TowerKeeper.gltf"):
            entries.append({"group": "art", "kind": "skeletal_mesh", "source": char_dir / name, "dest": "/Game/Art/Characters"})

        anim_dir = project_dir / "Art/Animations/Exports"
        for name in (
            "Anim_Idle.gltf", "Anim_Run.gltf", "Anim_Swing.gltf", "Anim_PerfectCounter.gltf",
            "Anim_RescueLift.gltf", "Anim_DashRescue.gltf", "Anim_SkillGaleBreak.gltf", "Anim_Stagger.gltf",
        ):
            entries.append({"group": "art", "kind": "animation", "source": anim_dir / name, "dest": "/Game/Art/Animations"})

    if scope in ("all", "audio"):
        for folder, field in (("SFX", "cues"), ("BGM", "tracks")):
            audio_dir = project_dir / "Audio" / folder
            spec = audio_dir / f"{folder.lower()}_project.json"
            config = json.loads(spec.read_text(encoding="utf-8"))
            items = config.get(field) if isinstance(config, dict) else None
            if not isinstance(items, list) or not items:
                raise ValueError(f"{spec} must define a non-empty {field} list")
            for item in items:
                entries.append({
                    "group": "audio",
                    "kind": "sound_wave",
                    "source": audio_dir / "Exports" / item["file"],
                    "dest": f"/Game/Audio/{folder}",
                })
    return entries


def run_dry_run(entries):
    missing = [str(e["source"]) for e in entries if not e["source"].is_file()]
    if missing:
        print("FAIL missing generated assets (run Scripts/build-assets.py --render first):", file=sys.stderr)
        for m in missing:
            print(f"  - {m}", file=sys.stderr)
        return 1
    by_kind = {}
    for e in entries:
        by_kind[e["kind"]] = by_kind.get(e["kind"], 0) + 1
    print(f"PASS dry-run manifest verified {len(entries)} UE5 assets: {by_kind}")
    return 0


def run_ue5_import(entries):
    try:
        import unreal  # type: ignore
    except ImportError:
        print("Unreal Editor Python module 'unreal' is unavailable outside UE5. Use --dry-run to validate paths.", file=sys.stderr)
        return 2

    tasks = []
    for item in entries:
        src = item["source"]
        if not src.is_file():
            raise FileNotFoundError(f"Missing asset export: {src}")
        task = unreal.AssetImportTask()
        task.filename = str(src)
        task.destination_path = item["dest"]
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    missing = [
        (item["source"], item["dest"])
        for item, task in zip(entries, tasks)
        if not task.get_objects()
    ]
    if missing:
        print("FAIL UE5 import produced no objects for:", file=sys.stderr)
        for source, destination in missing:
            print(f"  - {source} -> {destination}", file=sys.stderr)
        return 1

    print(f"PASS all {len(tasks)} UE5 import tasks produced objects")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dry-run", action="store_true", help="Validate manifest and source files without UE5")
    parser.add_argument("--only", choices=("all", "audio", "art"), default="all")
    args = parser.parse_args()

    project_dir = Path(__file__).resolve().parents[1]
    try:
        entries = build_manifest(project_dir, args.only)
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(f"FAIL could not build UE5 asset manifest: {error}", file=sys.stderr)
        return 1
    if args.dry_run:
        return run_dry_run(entries)
    return run_ue5_import(entries)


if __name__ == "__main__":
    raise SystemExit(main())
