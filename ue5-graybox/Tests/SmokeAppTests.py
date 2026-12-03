import fcntl
import json
import os
from pathlib import Path
import plistlib
import shutil
import signal
import subprocess
import sys
import tempfile
import time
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

    def write_app(self, code):
        self.executable.write_text(f"#!/usr/bin/env python3\n{code}", encoding="utf-8")
        self.executable.chmod(0o755)

    def run_smoke(self, code, timeout="5"):
        self.write_app(code)
        return subprocess.run([
            sys.executable, str(SCRIPT), os.fspath(self.app), os.fspath(self.logs), "--timeout", timeout,
        ], capture_output=True, text=True, timeout=10)

    def test_bundle_check_rejects_missing_and_nonexecutable_payload(self):
        def check():
            return subprocess.run([
                sys.executable, str(SCRIPT), os.fspath(self.app), os.fspath(self.logs), "--check-bundle",
            ], capture_output=True, text=True, timeout=10)

        missing = check()
        self.assertEqual(missing.returncode, 6, missing.stderr)
        self.assertIn("Invalid application bundle", missing.stderr)

        self.executable.write_text("#!/bin/sh\nexit 78\n", encoding="utf-8")
        self.executable.chmod(0o644)
        nonexecutable = check()
        self.assertEqual(nonexecutable.returncode, 6, nonexecutable.stderr)
        self.assertIn("not executable", nonexecutable.stderr)

        self.executable.chmod(0o755)
        valid = check()
        self.assertEqual(valid.returncode, 0, valid.stderr)
        self.assertFalse(self.logs.exists(), "bundle check must not launch the app")

    def test_mac_smoke_requires_matching_build_evidence(self):
        self.write_app(WRITE_RESULT)
        payload = self.contents / "Game.pak"
        payload.write_bytes(b"first cooked map")
        project = self.app.parent / "checkout"
        scripts = project / "Scripts"
        scripts.mkdir(parents=True)
        wrapper = scripts / "build-mac.sh"
        shutil.copyfile(SCRIPT.with_name(wrapper.name), wrapper)
        shutil.copyfile(SCRIPT, scripts / SCRIPT.name)

        def git(*args):
            return subprocess.check_output(
                ["git", "-C", str(project), "-c", "user.name=Fixture", "-c", "user.email=fixture@example.com", *args],
                text=True,
            ).strip()

        git("init", "-q")
        git("commit", "-qm", "Built version", "--allow-empty", "--no-gpg-sign")
        source = git("rev-parse", "HEAD")
        logs = project / "Saved" / "FeatherBuild"
        logs.mkdir(parents=True)
        (logs / "latest-package.txt").write_text(f"{self.app}\n", encoding="utf-8")
        fake_bin = project / "fixture-bin"
        fake_bin.mkdir()
        uname = fake_bin / "uname"
        uname.write_text("#!/bin/sh\nprintf 'Darwin\\n'\n", encoding="utf-8")
        uname.chmod(0o755)

        def smoke():
            return subprocess.run(
                ["bash", str(wrapper), "smoke"], env=dict(os.environ, PATH=f"{fake_bin}:{os.environ['PATH']}"),
                capture_output=True, text=True, timeout=10,
            )

        missing = smoke()
        self.assertEqual(missing.returncode, 6, missing.stdout + missing.stderr)
        self.assertIn("Invalid build evidence", missing.stderr)
        recorded = subprocess.run(
            [sys.executable, str(SCRIPT), str(self.app), str(logs), "--record-build", source],
            capture_output=True, text=True, timeout=10,
        )
        self.assertEqual(recorded.returncode, 0, recorded.stderr)
        proof = json.loads(self.app.with_name(self.app.name + ".build.json").read_text(encoding="utf-8"))

        matching = smoke()
        self.assertEqual(matching.returncode, 0, matching.stderr)
        self.assertIn("[FeatherSmoke] PASS", matching.stdout)
        saved, = logs.glob("smoke-*/build.json")
        self.assertEqual(json.loads(saved.read_text(encoding="utf-8")), proof)
        self.assertEqual(proof["source_commit"], source)

        payload.write_bytes(b"changed cooked map")
        changed = smoke()
        self.assertEqual(changed.returncode, 6, changed.stdout + changed.stderr)
        self.assertIn("contents differ", changed.stderr)

        payload.write_bytes(b"first cooked map")
        git("commit", "-qm", "Different checked-out version", "--allow-empty", "--no-gpg-sign")
        stale = smoke()
        self.assertEqual(stale.returncode, 6, stale.stdout + stale.stderr)
        self.assertIn(git("rev-parse", "HEAD"), stale.stderr)
        self.assertEqual(list(logs.glob("smoke-*/build.json")), [saved])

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

    def test_stops_a_hung_process_and_its_helper(self):
        helper_lock = self.app.parent / "helper.lock"
        helper = (
            "import fcntl, os, time\n"
            f"with open({str(helper_lock)!r}, 'w') as lock:\n"
            "    fcntl.flock(lock, fcntl.LOCK_EX)\n"
            "    lock.write(str(os.getpid()))\n"
            "    lock.flush()\n"
            "    time.sleep(20)\n"
        )
        hung = self.run_smoke(
            "import subprocess, sys\n"
            f"subprocess.Popen([sys.executable, '-c', {helper!r}]).wait()\n",
            timeout="2",
        )
        self.assertTrue(helper_lock.is_file(), "test helper failed to start")
        with helper_lock.open("r+") as lock:
            helper_pid = int(lock.read())
            deadline = time.monotonic() + 1
            while time.monotonic() < deadline:
                try:
                    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                except BlockingIOError:
                    time.sleep(0.025)
                else:
                    break
            else:
                os.kill(helper_pid, signal.SIGKILL)
                self.fail("app helper stayed alive after the smoke timeout")
        self.assertEqual(hung.returncode, 124, hung.stderr)
        self.assertIn("Smoke timed out", hung.stderr)


if __name__ == "__main__":
    unittest.main()
