#!/usr/bin/env python3
"""Own native logger fixtures and check real rotation, locks and concurrent writers."""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time

from runtime_logging_contract import ContractError, ENVIRONMENT_KEYS, STAMP, checked_json, physical_lines


def check(condition, message):
    if not condition:
        raise ContractError(message)


def invoke(probe, directory, data):
    env = os.environ.copy()
    for key in ENVIRONMENT_KEYS:
        env.pop(key, None)
    data = {"working_directory": str(directory), "environment": {"TEAQL_LOG_ENDPOINT": "events.log"}, **data}
    result = subprocess.run([str(probe)], input=json.dumps(data), capture_output=True, text=True,
                            cwd=directory, env=env, timeout=40)
    check(result.returncode == 0, "A native logger probe must finish successfully")
    lines = physical_lines(result.stdout)
    records = [line for line in lines if line.startswith("TEAQL_PROBE_RESULT ")]
    check(len(records) == 1, "Exactly one native probe result is required")
    return checked_json(records[0].removeprefix("TEAQL_PROBE_RESULT ")), result


def concurrent(probe, directory, processes):
    payload = {"mode": "threads", "count": 25, "environment": {
        "TEAQL_LOG_ENDPOINT": "events.log", "TEAQL_LOG_MAX_SIZE": "1K", "TEAQL_LOG_MAX_FILES": "1000"}}
    with ThreadPoolExecutor(max_workers=processes) as pool:
        futures = [pool.submit(invoke, probe, directory, payload) for _ in range(processes)]
        for future in futures:
            outcome, result = future.result()
            check(outcome.get("ok") is True and outcome.get("failed") == 0 and not result.stderr,
                  "All thread/process writes must complete without diagnostic failures")
    records = []
    for path in directory.iterdir():
        check(path.is_file() and (path.name == "events.log" or path.name.removeprefix("events.log.").isdigit()),
              "Only active and canonical archive files may remain after concurrent output")
        raw = path.read_bytes()
        check(len(raw) <= 1024, "Normal concurrent records respect the UTF-8 byte limit")
        check(raw.endswith(b"\n"), "Concurrent output must retain whole records")
        for line in physical_lines(raw.decode("utf-8")):
            value = checked_json(line)
            check(isinstance(value, dict) and value.get("runtime") == "cpp" and STAMP.fullmatch(value.get("timestamp", "")),
                  "Concurrent records must retain real C++/UTC identity")
            records.append(value)
    starts = [value for value in records if value.get("event") == "runtime.start"]
    events = [value for value in records if value.get("event") == "parallel.event"]
    check(len(starts) == processes and len(events) == processes * 100 and len(records) == processes * 101,
          "Concurrent rotation must lose, duplicate or interleave no record")
    check(Counter((value.get("worker"), value.get("index")) for value in events) ==
          Counter({(worker, index): processes for worker in range(4) for index in range(25)}),
          "Every independent worker record must be preserved exactly once")


def stale_lock(probe, directory):
    active = directory / "events.log"
    lock = directory / "events.log.lock"
    lock.write_text("Foreign lock must remain\n")
    started = time.monotonic()
    result, process = invoke(probe, directory, {"log_name": "SafeName"})
    elapsed = time.monotonic() - started
    check(result.get("ok") is False and elapsed >= 29, "A foreign lock uses the source's bounded 30-second wait")
    check(lock.read_text() == "Foreign lock must remain\n" and not active.exists(),
          "Failure must not remove a stale/foreign lock or create active output")
    diagnostics = [checked_json(line) for line in physical_lines(process.stderr)]
    check(len(diagnostics) == 1 and diagnostics[0].get("error_code") == "log_destination_unavailable"
          and str(directory) not in process.stderr and "Foreign lock" not in process.stderr,
          "Destination failures contain fixed codes and no paths or configuration values")


def environment_bytes(probe, directory):
    env = os.environb.copy()
    for key in ENVIRONMENT_KEYS:
        env.pop(key.encode(), None)
    env[b"TEAQL_DOMAIN"] = b"\xffsecret"
    env[b"TEAQL_LOG_FORMAT"] = b"\xffsecret"
    env[b"TEAQL_LOG_ENDPOINT"] = b"\xffsecret"
    data = {"working_directory": str(directory), "environment": None}
    process = subprocess.run([str(probe)], input=json.dumps(data).encode(), capture_output=True,
                             cwd=directory, env=env, timeout=10)
    check(process.returncode == 0 and not process.stderr, "Non-Unicode environment entries are omitted")
    result = checked_json(process.stdout.decode().removeprefix("TEAQL_PROBE_RESULT "))
    check(result.get("ok") is True and result.get("name") == "teaql" and result.get("format") == "json"
          and Path(result["path"]) == directory / "logs/teaql.log", "Invalid environment bytes cannot enter configuration")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--probe", type=Path, required=True)
    parser.add_argument("--contract", required=True, choices=["lifetimes", "closed_configuration", "failures", "byte_boundaries", "rollover", "canonical", "threads", "processes", "stale_lock", "environment_bytes"])
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="teaql_runtime_logging_native_" + args.contract + "_") as directory:
        owned = Path(directory)
        if args.contract in {"threads", "processes"}:
            concurrent(args.probe.resolve(), owned, 1 if args.contract == "threads" else 4)
        elif args.contract == "stale_lock":
            stale_lock(args.probe.resolve(), owned)
        elif args.contract == "environment_bytes":
            environment_bytes(args.probe.resolve(), owned)
        else:
            env = os.environ.copy()
            for key in ENVIRONMENT_KEYS:
                env.pop(key, None)
            env["TEAQL_LOG_ENDPOINT"] = "default_context.log"
            subprocess.run([str(args.cpp.resolve()), args.contract, str(owned)],
                           cwd=owned, env=env, check=True, timeout=40)
    print("RuntimeLogger native contract passed: " + args.contract)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit(str(error)) from error
