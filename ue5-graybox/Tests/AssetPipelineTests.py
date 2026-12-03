from contextlib import redirect_stderr, redirect_stdout
import io
import json
import py_compile
import runpy
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile
import types
import unittest
from unittest.mock import patch

PROJECT_DIR = Path(__file__).resolve().parents[1]
BUILD_ASSETS = PROJECT_DIR / "Scripts" / "build-assets.py"
IMPORT_ASSETS = PROJECT_DIR / "Scripts" / "import-ue5-assets.py"


class AssetPipelineTests(unittest.TestCase):
    def test_import_script_compiles_cleanly(self):
        py_compile.compile(str(IMPORT_ASSETS), doraise=True)

    def run_mock_import(self, imported_objects):
        class ImportTask:
            def get_objects(self):
                return self.objects

        def import_asset_tasks(tasks):
            for task, objects in zip(tasks, imported_objects, strict=True):
                task.objects = objects

        unreal = types.SimpleNamespace(
            AssetImportTask=ImportTask,
            AssetToolsHelpers=types.SimpleNamespace(
                get_asset_tools=lambda: types.SimpleNamespace(
                    import_asset_tasks=import_asset_tasks,
                ),
            ),
        )
        run_import = runpy.run_path(str(IMPORT_ASSETS))["run_ue5_import"]
        with tempfile.TemporaryDirectory() as directory:
            entries = []
            for filename in ("good.obj", "other.obj"):
                source = Path(directory) / filename
                source.touch()
                entries.append({"source": source, "dest": "/Game/Art/Test"})

            stdout, stderr = io.StringIO(), io.StringIO()
            with patch.dict(sys.modules, {"unreal": unreal}):
                with redirect_stdout(stdout), redirect_stderr(stderr):
                    status = run_import(entries)
        return status, stdout.getvalue(), stderr.getvalue()

    def test_import_rejects_a_partial_batch_without_objects(self):
        status, stdout, stderr = self.run_mock_import([[object()], []])
        self.assertEqual(status, 1)
        self.assertNotIn("PASS", stdout)
        self.assertIn("other.obj", stderr)
        self.assertNotIn("good.obj", stderr)

    def test_import_accepts_a_batch_when_each_task_produces_objects(self):
        status, stdout, stderr = self.run_mock_import([[object()], [object()]])
        self.assertEqual(status, 0)
        self.assertIn("PASS all 2 UE5 import tasks produced objects", stdout)
        self.assertEqual(stderr, "")

    def test_asset_build_fails_when_a_selected_generator_is_missing(self):
        with tempfile.TemporaryDirectory() as directory:
            project = Path(directory)
            build = project / "Scripts" / BUILD_ASSETS.name
            build.parent.mkdir()
            shutil.copyfile(BUILD_ASSETS, build)
            for path in ("Art/CourtAndGear/build_court_gear.py", "Art/Animations/build_animations.py"):
                generator = project / path
                generator.parent.mkdir(parents=True)
                generator.write_text("raise SystemExit(0)\n", encoding="utf-8")

            for mode in ("--render", "--verify"):
                with self.subTest(mode=mode):
                    result = subprocess.run(
                        [sys.executable, str(build), mode, "--only", "art"],
                        capture_output=True, text=True, timeout=30,
                    )
                    self.assertNotEqual(result.returncode, 0, result.stdout)
                    self.assertNotIn("PASS build-assets", result.stdout)
                    self.assertIn("Art/Characters/build_characters.py", result.stderr)

    def test_audio_dry_run_requires_complete_manifests(self):
        cases = (
            (None, None, "sfx_project.json"),
            (None, 1, "sfx_project.json"),
            (1, None, "bgm_project.json"),
            (0, 1, "non-empty cues"),
            (1, 0, "non-empty tracks"),
            (1, 1, None),
        )
        for sfx_count, bgm_count, error in cases:
            with self.subTest(sfx=sfx_count, bgm=bgm_count), tempfile.TemporaryDirectory() as directory:
                project = Path(directory)
                importer = project / "Scripts" / IMPORT_ASSETS.name
                importer.parent.mkdir()
                shutil.copyfile(IMPORT_ASSETS, importer)
                for folder, field, count in (("SFX", "cues", sfx_count), ("BGM", "tracks", bgm_count)):
                    if count is None:
                        continue
                    audio = project / "Audio" / folder
                    exports = audio / "Exports"
                    exports.mkdir(parents=True)
                    (exports / "Test.wav").touch()
                    spec = audio / f"{folder.lower()}_project.json"
                    spec.write_text(json.dumps({field: [{"file": "Test.wav"}] * count}), encoding="utf-8")

                result = subprocess.run(
                    [sys.executable, str(importer), "--dry-run", "--only", "audio"],
                    capture_output=True, text=True, timeout=30,
                )
                if error is None:
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn("2 UE5 assets", result.stdout)
                else:
                    self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
                    self.assertNotIn("PASS", result.stdout)
                    self.assertIn(error, result.stderr)

    def test_art_render_verify_and_dry_run_manifest(self):
        render = subprocess.run(
            [sys.executable, str(BUILD_ASSETS), "--render", "--only", "art"],
            capture_output=True, text=True, timeout=60,
        )
        self.assertEqual(render.returncode, 0, render.stderr + render.stdout)

        verify = subprocess.run(
            [sys.executable, str(BUILD_ASSETS), "--verify", "--strict-sha", "--only", "art"],
            capture_output=True, text=True, timeout=60,
        )
        self.assertEqual(verify.returncode, 0, verify.stderr + verify.stdout)

        dry_run = subprocess.run(
            [sys.executable, str(IMPORT_ASSETS), "--dry-run", "--only", "art"],
            capture_output=True, text=True, timeout=30,
        )
        self.assertEqual(dry_run.returncode, 0, dry_run.stderr + dry_run.stdout)
        self.assertIn("17 UE5 assets", dry_run.stdout)


if __name__ == "__main__":
    unittest.main()
