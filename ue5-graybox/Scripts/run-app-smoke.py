#!/usr/bin/env python3
"""Run an archived FoldedFeather.app with a fresh log and a startup deadline."""

import argparse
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", type=Path)
    parser.add_argument("logs", type=Path)
    parser.add_argument("--check-bundle", action="store_true", help="Validate the bundle without launching it")
    parser.add_argument("--timeout", type=float, default=120)
    args = parser.parse_args()
    if not math.isfinite(args.timeout) or args.timeout <= 0:
        parser.error("--timeout must be a positive, finite number of seconds")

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

    try:
        log_root = args.logs.resolve()
        log_root.mkdir(parents=True, exist_ok=True)
        run_log = Path(mkdtemp(prefix="smoke-", dir=log_root))
        engine_log = run_log / "engine.log"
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
