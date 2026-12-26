#!/usr/bin/env python3
"""Read the active Codex account windows through the app-server protocol."""

import argparse
import asyncio
from contextlib import suppress
import json
import math
import re


async def rpc(proc, message):
    proc.stdin.write((json.dumps(message) + "\n").encode())
    await proc.stdin.drain()
    if "id" not in message:
        return {}

    while line := await proc.stdout.readline():
        reply = json.loads(line)
        if reply.get("id") == message["id"]:
            return reply
    raise EOFError


async def read_limits():
    proc = await asyncio.create_subprocess_exec(
        "codex", "app-server", "--stdio",
        stdin=asyncio.subprocess.PIPE,
        stdout=asyncio.subprocess.PIPE,
        stderr=asyncio.subprocess.DEVNULL,
    )
    try:
        initialized = await asyncio.wait_for(rpc(proc, {
            "id": 1,
            "method": "initialize",
            "params": {"clientInfo": {"name": "featherblade-quota-check", "version": "1.0.0"}},
        }), timeout=6)
        if "error" in initialized:
            return {"error": "initialization_failed"}
        await rpc(proc, {"method": "initialized"})
        reply = await asyncio.wait_for(rpc(proc, {"id": 2, "method": "account/rateLimits/read"}), timeout=8)
        if "error" in reply:
            msg = str(reply["error"].get("message", ""))
            status = re.search(r"\b([45]\d\d) [A-Z][a-z]", msg)
            return {"error": f"http_{status[1]}" if status else "provider_unavailable"}
        return reply.get("result") or {}
    finally:
        if proc.returncode is None:
            with suppress(ProcessLookupError):
                proc.terminate()
            try:
                await asyncio.wait_for(proc.wait(), timeout=2)
            except TimeoutError:
                with suppress(ProcessLookupError):
                    proc.kill()
                await proc.wait()


def assess(result, threshold):
    windows = []
    snapshots = [result.get("rateLimits"), (result.get("rateLimitsByLimitId") or {}).get("codex")]
    for snapshot in snapshots:
        if not isinstance(snapshot, dict):
            continue
        for name in ("primary", "secondary"):
            window = snapshot.get(name)
            if not isinstance(window, dict):
                continue
            used = window.get("usedPercent")
            if type(used) not in (int, float) or not math.isfinite(used) or not 0 <= used <= 100:
                continue
            entry = {
                "window": name, "used_percent": used,
                "duration_minutes": window.get("windowDurationMins"), "resets_at": window.get("resetsAt"),
            }
            if entry not in windows:
                windows.append(entry)
    if not windows:
        return {"state": "unknown", "reason": result.get("error", "no_usage_window")}, 20
    low = any(w["used_percent"] >= threshold for w in windows)
    return {"state": "near_limit" if low else "available", "windows": windows}, 10 if low else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--used-threshold", type=int, default=90)
    args = parser.parse_args()
    if not 1 <= args.used_threshold <= 100:
        parser.error("--used-threshold must be between 1 and 100")
    try:
        limits = asyncio.run(read_limits())
    except FileNotFoundError:
        limits = {"error": "codex_cli_missing"}
    except (EOFError, OSError, TimeoutError, ValueError):
        limits = {"error": "rpc_unavailable"}
    report, status = assess(limits, args.used_threshold)
    print(json.dumps(report, ensure_ascii=False))
    return status


if __name__ == "__main__":
    raise SystemExit(main())
