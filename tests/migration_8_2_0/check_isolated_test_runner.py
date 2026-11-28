"""Exercise real isolated test processes, including concurrent and cancelled work."""

import argparse
import importlib.util
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time


ROOT = Path(__file__).resolve().parents[2]
RUNNER = ROOT / "scripts/run_isolated_test.py"


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def load_runner():
    spec = importlib.util.spec_from_file_location("teaql_isolated_test_runner", RUNNER)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def check():
    runner = load_runner()
    cases = []
    invalid = (None, [], "command", ["relative"], [""], [sys.executable, 1],
               [sys.executable, "bad\0argument"])
    for command in invalid:
        try:
            runner.validate_command(command)
        except ValueError:
            continue
        raise RuntimeError("Imported validation admitted an invalid command")
    cases.append({"name": "imported_invalid_commands", "rejected": len(invalid)})

    with tempfile.TemporaryDirectory(prefix="teaql_runner_controls_") as directory:
        base = Path(directory)
        work = base / "work"
        work.mkdir()
        probe = base / "probe.py"
        probe.write_text(
            "from pathlib import Path\n"
            "import json, os, signal, sys, time\n"
            "mode = sys.argv[1]\n"
            "Path('owned_output').write_text('disposable')\n"
            "if mode == 'echo':\n"
            "    print(json.dumps({'cwd': str(Path.cwd()), 'args': sys.argv[3:],\n"
            "                      'input': sys.stdin.read(), 'env': os.getenv('TEAQL_RUNNER_WITNESS')}))\n"
            "    print('diagnostic witness', file=sys.stderr)\n"
            "    sys.exit(int(sys.argv[2]))\n"
            "if mode == 'wait':\n"
            "    if sys.argv[3] == 'ignore':\n"
            "        signal.signal(signal.SIGTERM, signal.SIG_IGN)\n"
            "    Path(sys.argv[2]).write_text(json.dumps({'cwd': str(Path.cwd()), 'pid': os.getpid()}))\n"
            "    time.sleep(30)\n"
            "if mode == 'signal':\n"
            "    os.kill(os.getpid(), signal.SIGTERM)\n"
        )
        prefix = [sys.executable, "-B"]
        if sys.flags.optimize:
            prefix.append("-O")
        cli = prefix + [str(RUNNER), "--temporary-root", str(work), "--"]
        import_code = (
            "import importlib.util,sys;"
            "s=importlib.util.spec_from_file_location('runner',sys.argv[1]);"
            "m=importlib.util.module_from_spec(s);s.loader.exec_module(m);"
            "sys.exit(m.run(sys.argv[3:],sys.argv[2]))"
        )
        imported = prefix + ["-c", import_code, str(RUNNER), str(work)]
        env = dict(os.environ, TEAQL_RUNNER_WITNESS="preserved")
        for entry, invocation in (("cli", cli), ("imported", imported)):
            for code in (0, 23):
                process = subprocess.run(
                    invocation + [sys.executable, str(probe), "echo", str(code),
                                  "", "two words", ";literal", "--literal"],
                    input="stdin witness\n", text=True, capture_output=True, env=env, timeout=15,
                )
                require(process.returncode == code, entry + " did not preserve child status")
                observed = json.loads(process.stdout)
                require(observed["args"] == ["", "two words", ";literal", "--literal"],
                        entry + " changed child arguments")
                require(observed["input"] == "stdin witness\n" and observed["env"] == "preserved",
                        entry + " changed standard input or environment")
                require(process.stderr == "diagnostic witness\n", entry + " changed diagnostics")
                require(Path(observed["cwd"]).parent == work and not Path(observed["cwd"]).exists(),
                        entry + " did not remove only its owned child directory")
                cases.append({"name": entry + "_status_" + str(code), "exit_code": code})

        for tail in ([], ["relative_command"], [str(base / "missing_executable")]):
            process = subprocess.run(cli + tail, text=True, capture_output=True, timeout=15)
            require(process.returncode == 127 and "Isolated test could not start:" in process.stderr,
                    "CLI admitted an invalid or missing command")
        cases.append({"name": "cli_invalid_or_missing_commands", "rejected": 3})

        children = []
        try:
            for index in range(2):
                ready = base / ("ready_" + str(index))
                child = subprocess.Popen(cli + [sys.executable, str(probe), "wait", str(ready), "normal"])
                children.append((child, ready))
            deadline = time.monotonic() + 10
            while not all(ready.exists() for _, ready in children):
                require(time.monotonic() < deadline, "Concurrent child did not become ready")
                require(all(child.poll() is None for child, _ in children), "Concurrent child exited early")
                time.sleep(0.02)
            observations = [json.loads(ready.read_text()) for _, ready in children]
            require(len({item["cwd"] for item in observations}) == 2, "Concurrent tests share a directory")
            children[0][0].send_signal(signal.SIGINT)
            require(children[0][0].wait(timeout=10) == -signal.SIGINT, "SIGINT was not propagated")
            require(children[1][0].poll() is None and Path(observations[1]["cwd"]).is_dir(),
                    "Cancelling one test affected another")
            children[1][0].terminate()
            require(children[1][0].wait(timeout=10) == -signal.SIGTERM, "SIGTERM was not propagated")
            require(all(not Path(item["cwd"]).exists() for item in observations),
                    "Cancelled tests retained their directories")
            cases.append({"name": "concurrent_isolation_and_cancellation", "children": 2})
        finally:
            for child, _ in children:
                if child.poll() is None:
                    child.terminate()
                child.wait(timeout=10)

        ready = base / "ignores_term"
        child = subprocess.Popen(cli + [sys.executable, str(probe), "wait", str(ready), "ignore"])
        try:
            deadline = time.monotonic() + 10
            while not ready.exists():
                require(time.monotonic() < deadline and child.poll() is None,
                        "Ignoring child did not become ready")
                time.sleep(0.02)
            observed = json.loads(ready.read_text())
            child.terminate()
            require(child.wait(timeout=10) == -signal.SIGTERM, "Cancellation status changed after escalation")
            require(not Path(observed["cwd"]).exists(), "Ignoring child directory was not removed")
            try:
                os.kill(observed["pid"], 0)
            except ProcessLookupError:
                pass
            else:
                raise RuntimeError("Ignoring child was not reaped before cleanup")
            cases.append({"name": "cancel_escalation_and_reap"})
        finally:
            if child.poll() is None:
                child.terminate()
            child.wait(timeout=10)

        process = subprocess.run(cli + [sys.executable, str(probe), "signal"], timeout=15)
        require(process.returncode == -signal.SIGTERM, "Child signal status was not preserved")
        require(not list(work.iterdir()), "Test runner left disposable outputs")
        cases.append({"name": "child_signal_and_cleanup", "signal": "SIGTERM"})

    return {"complete": True, "python_optimization": sys.flags.optimize, "cases": cases,
            "temporary_outputs_removed": True, "production_changed": False}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    report = check()
    if args.output:
        args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report))
