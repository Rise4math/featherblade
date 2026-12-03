#!/usr/bin/env python3
"""Run an archived FoldedFeather.app with a fresh log and a startup deadline."""

import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import plistlib
import re
import signal
import subprocess
import sys
from tempfile import mkdtemp


PASS = re.compile(r"\[FeatherSmoke\] PASS score=\d+-\d+ longest=\d+ ticks=\d+")


def directory_digest(root):
    root = root.resolve(strict=True)
    if not root.is_dir():
        raise NotADirectoryError(root)
    digest = hashlib.sha256()
    for path in sorted(root.rglob("*")):
        if path.is_symlink():
            path.resolve(strict=True).relative_to(root)
            value = b"L" + os.fsencode(os.readlink(path)) + b"\0"
        elif path.is_file():
            file_digest = hashlib.sha256()
            with path.open("rb") as stream:
                for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                    file_digest.update(chunk)
            value = b"F" + file_digest.digest()
        else:
            continue
        digest.update(os.fsencode(path.relative_to(root).as_posix()) + b"\0" + value)
    return digest.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", nargs="?", type=Path)
    parser.add_argument("logs", nargs="?", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check-bundle", action="store_true", help="Validate the bundle without launching it")
    mode.add_argument("--record-build", metavar="COMMIT", help="Save the build revision and bundle fingerprint")
    mode.add_argument("--expect-source", metavar="COMMIT", help="Verify archived build evidence before launch")
    mode.add_argument("--fingerprint-content", type=Path, help="Print the fingerprint of project Content inputs")
    parser.add_argument("--content-sha256", help="Fingerprint of the current project Content inputs")
    parser.add_argument("--timeout", type=float, default=120)
    args = parser.parse_args()
    if not math.isfinite(args.timeout) or args.timeout <= 0:
        parser.error("--timeout must be a positive, finite number of seconds")

    if args.fingerprint_content is not None:
        try:
            print(directory_digest(args.fingerprint_content))
            return 0
        except (OSError, RuntimeError, ValueError) as error:
            print(f"Could not fingerprint project Content: {error}", file=sys.stderr)
            return 6
    if args.app is None or args.logs is None:
        parser.error("app and logs are required for bundle checks and smoke")

    app = args.app.resolve()
    try:
        with (app / "Contents" / "Info.plist").open("rb") as plist:
            name = plistlib.load(plist)["CFBundleExecutable"]
        if not isinstance(name, str) or not name or Path(name).name != name or name in {".", ".."}:
            raise ValueError("CFBundleExecutable must be a file name")
        executable = app / "Contents" / "MacOS" / name
        if not executable.is_file():
            raise FileNotFoundError(executable)
        if not os.access(executable, os.X_OK):
            raise PermissionError(f"Bundle executable is not executable: {executable}")
    except (OSError, ValueError, KeyError, TypeError, plistlib.InvalidFileException) as error:
        print(f"Invalid application bundle: {error}", file=sys.stderr)
        return 6
    if args.check_bundle:
        return 0

    evidence = None
    source = args.record_build if args.record_build is not None else args.expect_source
    if source is not None:
        try:
            if not re.fullmatch(r"[0-9a-f]{40}|[0-9a-f]{64}", source):
                raise ValueError("Expected a full Git commit ID")
            content = args.content_sha256
            if content is None or not re.fullmatch(r"[0-9a-f]{64}", content):
                raise ValueError("Expected a project Content SHA-256")
            sidecar = app.with_name(app.name + ".build.json")
            if args.expect_source:
                recorded = json.loads(sidecar.read_text(encoding="utf-8"))
                if not isinstance(recorded, dict) or recorded.get("source_commit") != source:
                    raise ValueError(f"Archived app was not built from expected commit {source}")
                if recorded.get("content_sha256") != content:
                    raise ValueError("Archived app does not match the current project Content")
            evidence = {
                "source_commit": source,
                "content_sha256": content,
                "bundle_sha256": directory_digest(app),
            }
            if args.record_build:
                sidecar.write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
                print(f"Build evidence: {sidecar}")
                return 0
            if recorded.get("bundle_sha256") != evidence["bundle_sha256"]:
                raise ValueError("Archived app contents differ from the recorded bundle")
        except (OSError, RuntimeError, ValueError) as error:
            print(f"Invalid build evidence: {error}", file=sys.stderr)
            return 6

    try:
        log_root = args.logs.resolve()
        log_root.mkdir(parents=True, exist_ok=True)
        run_log = Path(mkdtemp(prefix="smoke-", dir=log_root))
        engine_log = run_log / "engine.log"
        if evidence:
            (run_log / "build.json").write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
        print(f"Application: {app}\nSmoke logs: {run_log}", flush=True)
        with (run_log / "stdout.log").open("wb") as output:
            with subprocess.Popen([
                str(executable), "-FeatherAuto", "-FeatherSeed=1", "-unattended", "-nullrhi",
                "-nosound", "-nosplash", "-stdout", "-FullStdOutLogOutput", f"-abslog={engine_log}",
            ], stdout=output, stderr=subprocess.STDOUT, start_new_session=True) as process:
                try:
                    exit_code = process.wait(timeout=args.timeout)
                except BaseException:
                    # A hung app can leave a helper in its process group.
                    try:
                        os.killpg(process.pid, signal.SIGKILL)
                    except ProcessLookupError:
                        pass
                    process.wait()
                    raise
        if exit_code != 0:
            print(f"Application exited with status {exit_code}. Inspect {run_log}.", file=sys.stderr)
            return 7
        if engine_log.is_file():
            for line in engine_log.read_text(encoding="utf-8", errors="replace").splitlines():
                if match := PASS.search(line):
                    print(match.group())
                    return 0
        print(f"No successful expedition marker in {engine_log}.", file=sys.stderr)
        return 7
    except subprocess.TimeoutExpired:
        print(f"Smoke timed out after {args.timeout:g}s. Inspect {run_log}.", file=sys.stderr)
        return 124
    except OSError as error:
        print(f"Could not run smoke: {error}", file=sys.stderr)
        return 7


if __name__ == "__main__":
    raise SystemExit(main())
