import py_compile
from pathlib import Path
import subprocess
import sys
import unittest

PROJECT_DIR = Path(__file__).resolve().parents[1]
BUILD_ASSETS = PROJECT_DIR / "Scripts" / "build-assets.py"
IMPORT_ASSETS = PROJECT_DIR / "Scripts" / "import-ue5-assets.py"


class AssetPipelineTests(unittest.TestCase):
    def test_import_script_compiles_cleanly(self):
        py_compile.compile(str(IMPORT_ASSETS), doraise=True)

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
