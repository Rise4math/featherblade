import os
from pathlib import Path
import plistlib
import subprocess
import sys
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "Scripts" / "run-app-smoke.py"
LOG_RESULT = "LogFeather: Display: [FeatherSmoke] PASS score=7-4 longest=13 ticks=17893"
WRITE_RESULT = (
    "from pathlib import Path\n"
    "import sys\n"
    "assert sys.argv[1:3] == ['-FeatherAuto', '-FeatherSeed=1']\n"
    "log = next(a.split('=', 1)[1] for a in sys.argv if a.startswith('-abslog='))\n"
    f"Path(log).write_text({LOG_RESULT!r}, encoding='utf-8')\n"
)


class SmokeAppTests(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory(prefix="Feather Smoke ")
        self.addCleanup(scratch.cleanup)
        root = Path(scratch.name)
        self.app = root / "FoldedFeather.app"
        self.contents = self.app / "Contents"
        self.executable = self.contents / "MacOS" / "FoldedFeather"
        self.executable.parent.mkdir(parents=True)
        self.logs = root / "saved logs"
        with (self.contents / "Info.plist").open("wb") as plist:
            plistlib.dump({"CFBundleExecutable": self.executable.name}, plist)

    def run_smoke(self, code, timeout="5"):
        self.executable.write_text(f"#!/usr/bin/env python3\n{code}", encoding="utf-8")
        self.executable.chmod(0o755)
        return subprocess.run([
            sys.executable, str(SCRIPT), os.fspath(self.app), os.fspath(self.logs), "--timeout", timeout,
        ], capture_output=True, text=True, timeout=10)

    def test_requires_a_fresh_engine_result(self):
        successful = self.run_smoke(WRITE_RESULT)
        self.assertEqual(successful.returncode, 0, successful.stderr)
        self.assertIn("[FeatherSmoke] PASS", successful.stdout)
        previous_log, = self.logs.glob("smoke-*/engine.log")

        # A process that exits cleanly and prints a marker only to stdout has no engine result.
        no_engine_log = self.run_smoke(f"print({LOG_RESULT!r})\n")
        self.assertEqual(no_engine_log.returncode, 7, no_engine_log.stderr)
        self.assertIn("No successful expedition marker", no_engine_log.stderr)
        self.assertEqual(list(self.logs.glob("smoke-*/engine.log")), [previous_log])
        self.assertEqual(len(list(self.logs.glob("smoke-*/stdout.log"))), 2)

    def test_rejects_a_pass_marker_from_a_crashed_run(self):
        failed = self.run_smoke(WRITE_RESULT + "sys.exit(1)\n")
        self.assertEqual(failed.returncode, 7, failed.stderr)
        self.assertIn("exited with status 1", failed.stderr)

    def test_stops_a_hung_process(self):
        hung = self.run_smoke("import time\ntime.sleep(20)\n", timeout="0.15")
        self.assertEqual(hung.returncode, 124, hung.stderr)
        self.assertIn("Smoke timed out", hung.stderr)


if __name__ == "__main__":
    unittest.main()
