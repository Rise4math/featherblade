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

    def git(self, project, *args):
        return subprocess.check_output(
            ["git", "-C", str(project), "-c", "user.name=Fixture", "-c", "user.email=fixture@example.com", *args],
            text=True,
        ).strip()

    def write_tool(self, path, code):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("#!/bin/bash\n" + code, encoding="utf-8")
        path.chmod(0o755)

    def mac_checkout(self):
        project = self.app.parent / "checkout"
        scripts = project / "Scripts"
        scripts.mkdir(parents=True)
        shutil.copyfile(SCRIPT.with_name("build-mac.sh"), scripts / "build-mac.sh")
        shutil.copyfile(SCRIPT, scripts / SCRIPT.name)
        (project / "FoldedFeather.uproject").write_text("{}", encoding="utf-8")
        (project / "Content").mkdir()
        self.git(project, "init", "-q")
        self.git(project, "add", "Scripts", "FoldedFeather.uproject")
        self.git(project, "commit", "-qm", "Built version", "--no-gpg-sign")

        fake_bin = self.app.parent / "fixture-bin"
        self.write_tool(fake_bin / "uname", "if [[ $1 == -s ]]; then echo Darwin; else echo arm64; fi\n")
        return project, dict(os.environ, PATH=f"{fake_bin}:{os.environ['PATH']}")

    def run_mac(self, project, env, mode):
        return subprocess.run(
            ["bash", str(project / "Scripts/build-mac.sh"), mode], env=env,
            capture_output=True, text=True, timeout=20,
        )

    def test_mac_smoke_requires_matching_build_evidence(self):
        self.write_app(WRITE_RESULT)
        payload = self.contents / "Game.pak"
        payload.write_bytes(b"first cooked map")
        project, env = self.mac_checkout()
        source = self.git(project, "rev-parse", "HEAD")
        logs = project / "Saved" / "FeatherBuild"
        logs.mkdir(parents=True)
        (logs / "latest-package.txt").write_text(f"{self.app}\n", encoding="utf-8")

        missing = self.run_mac(project, env, "smoke")
        self.assertEqual(missing.returncode, 6, missing.stdout + missing.stderr)
        self.assertIn("Invalid build evidence", missing.stderr)
        content = subprocess.check_output(
            [sys.executable, str(SCRIPT), "--fingerprint-content", str(project / "Content")], text=True,
        ).strip()
        recorded = subprocess.run(
            [sys.executable, str(SCRIPT), str(self.app), str(logs), "--record-build", source,
             "--content-sha256", content],
            capture_output=True, text=True, timeout=10,
        )
        self.assertEqual(recorded.returncode, 0, recorded.stderr)
        record = self.app.with_name(self.app.name + ".build.json")
        proof = json.loads(record.read_text(encoding="utf-8"))
        legacy = dict(proof)
        del legacy["content_sha256"]
        record.write_text(json.dumps(legacy), encoding="utf-8")
        unstamped = self.run_mac(project, env, "smoke")
        self.assertEqual(unstamped.returncode, 6, unstamped.stdout + unstamped.stderr)
        self.assertIn("project Content", unstamped.stderr)
        record.write_text(json.dumps(proof), encoding="utf-8")

        matching = self.run_mac(project, env, "smoke")
        self.assertEqual(matching.returncode, 0, matching.stderr)
        self.assertIn("[FeatherSmoke] PASS", matching.stdout)
        saved, = logs.glob("smoke-*/build.json")
        self.assertEqual(json.loads(saved.read_text(encoding="utf-8")), proof)
        self.assertEqual(proof["source_commit"], source)

        payload.write_bytes(b"changed cooked map")
        changed = self.run_mac(project, env, "smoke")
        self.assertEqual(changed.returncode, 6, changed.stdout + changed.stderr)
        self.assertIn("contents differ", changed.stderr)

        payload.write_bytes(b"first cooked map")
        self.git(project, "commit", "-qm", "Different checked-out version", "--allow-empty", "--no-gpg-sign")
        stale = self.run_mac(project, env, "smoke")
        self.assertEqual(stale.returncode, 6, stale.stdout + stale.stderr)
        self.assertIn(self.git(project, "rev-parse", "HEAD"), stale.stderr)
        self.assertEqual(list(logs.glob("smoke-*/build.json")), [saved])

    def test_mac_package_binds_generated_and_reused_content(self):
        self.write_app(WRITE_RESULT)
        project, env = self.mac_checkout()
        fake_bin = self.app.parent / "fixture-bin"
        for command in ("sw_vers", "xcode-select", "xcodebuild", "xcrun"):
            self.write_tool(fake_bin / command, "exit 0\n")
        self.write_tool(fake_bin / "plutil", "if [[ $2 == MajorVersion ]]; then echo 5; else echo 6; fi\n")

        engine = self.app.parent / "UE_5.6" / "Engine"
        self.write_tool(engine / "Build/BatchFiles/Mac/Build.sh", "exit 0\n")
        (engine / "Build/Build.version").write_text('{"MajorVersion":5,"MinorVersion":6}', encoding="utf-8")
        self.write_tool(
            engine / "Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor",
            'set -e\ncontent="${1%/*}/Content"\n'
            'mkdir -p "$content/Maps" "$content/Graybox"\n'
            'for asset in "$content/Maps/Graybox.umap" "$content/Graybox/BP_GrayboxMatch.uasset"; do\n'
            '  [[ -e "$asset" ]] || printf "generated asset" > "$asset"\n'
            'done\n',
        )
        self.write_tool(
            engine / "Build/BatchFiles/RunUAT.sh",
            'set -e\nfor arg in "$@"; do\n'
            '  case "$arg" in -archivedirectory=*) archive="${arg#*=}" ;; esac\n'
            'done\n'
            'cp -R "$FEATHER_TEST_APP" "$archive/FoldedFeather.app"\n'
            'if [[ ${FEATHER_TEST_CHANGE_DURING_COOK:-0} == 1 ]]; then\n'
            '  printf "changed during cook" > "$FEATHER_TEST_MAP"\n'
            'fi\n',
        )
        court = project / "Content/Maps/Graybox.umap"
        blueprint = project / "Content/Graybox/BP_GrayboxMatch.uasset"
        material = project / "Content/Art/Court/MI_Court.uasset"
        material.parent.mkdir(parents=True)
        material.write_bytes(b"imported material")
        env.update(UE_ROOT=str(engine.parent), FEATHER_TEST_APP=str(self.app), FEATHER_TEST_MAP=str(court))
        source = self.git(project, "rev-parse", "HEAD")
        pointer = project / "Saved/FeatherBuild/latest-package.txt"

        first = self.run_mac(project, env, "package")
        self.assertEqual(first.returncode, 0, first.stdout + first.stderr)
        first_app = Path(pointer.read_text(encoding="utf-8").strip())
        success = self.run_mac(project, env, "smoke")
        self.assertEqual(success.returncode, 0, success.stderr)

        for asset in (court, blueprint, material):
            with self.subTest(asset=asset.name):
                original = asset.read_bytes()
                asset.write_bytes(b"locally edited asset")
                stale = self.run_mac(project, env, "smoke")
                asset.write_bytes(original)
                self.assertEqual(stale.returncode, 6, stale.stdout + stale.stderr)
                self.assertIn("project Content", stale.stderr)

        court.write_bytes(b"reused local map")
        second = self.run_mac(project, env, "package")
        self.assertEqual(second.returncode, 0, second.stdout + second.stderr)
        self.assertEqual(court.read_bytes(), b"reused local map")
        second_app = Path(pointer.read_text(encoding="utf-8").strip())
        first_record, second_record = [
            json.loads(app.with_name(app.name + ".build.json").read_text(encoding="utf-8"))
            for app in (first_app, second_app)
        ]
        self.assertEqual(first_record["source_commit"], source)
        self.assertEqual(second_record["source_commit"], source)
        self.assertNotEqual(first_record["content_sha256"], second_record["content_sha256"])
        matching = self.run_mac(project, env, "smoke")
        self.assertEqual(matching.returncode, 0, matching.stderr)

        drift = self.run_mac(project, dict(env, FEATHER_TEST_CHANGE_DURING_COOK="1"), "package")
        self.assertEqual(drift.returncode, 8, drift.stdout + drift.stderr)
        self.assertIn("Content changed during packaging", drift.stderr)
        self.assertEqual(Path(pointer.read_text(encoding="utf-8").strip()), second_app)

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
