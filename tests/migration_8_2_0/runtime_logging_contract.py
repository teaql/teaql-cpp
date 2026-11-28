#!/usr/bin/env python3
"""Shared unconditional validation and isolated RuntimeLogger observations."""
import hashlib
import json
import os
from collections import Counter
from pathlib import Path, PurePosixPath
import posixpath
import re
import subprocess
import tempfile
from urllib.parse import unquote

from compare_model_json import ContractError, checked_json, equivalent

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
SCHEMA = "teaql.cpp.runtime_logging_observations.v1"
ENVIRONMENT_KEYS = {"TEAQL_DOMAIN", "TEAQL_LOG_ENDPOINT", "TEAQL_LOG_MAX_SIZE", "TEAQL_LOG_MAX_FILES", "TEAQL_LOG_FORMAT"}
STAMP = re.compile(r"\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}\.\d{3}Z")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def relative_path(value):
    if not isinstance(value, str) or not value or value == "." or PurePosixPath(value).is_absolute() or ".." in PurePosixPath(value).parts or "\x00" in value:
        raise ContractError("A nonempty owned relative path is required")
    return value


def string_map(value):
    return isinstance(value, dict) and all(isinstance(key, str) and isinstance(item, str) for key, item in value.items())


def validate_destination(case):
    data = case["input"]
    if data.get("mode") == "size":
        return
    env = data.get("environment")
    if env is None:
        env = case["process_environment"]
    endpoint = env.get("TEAQL_LOG_ENDPOINT")
    if not endpoint:
        name = data.get("log_name")
        if name is None:
            name = env.get("TEAQL_DOMAIN") or (data.get("model_names", [])[0] if len(data.get("model_names", [])) == 1 else "teaql")
        endpoint = "logs/" + name + ".log"
    if endpoint in {"stdout", "stderr", "-"}:
        return
    value = endpoint.replace("$ROOT", "/teaql-owned-root")
    if value.startswith("file:"):
        value = "".join(c for c in value[5:] if c not in "\t\r\n").replace("\\", "/").rstrip("".join(chr(i) for i in range(33)))
        if value.startswith("//"):
            authority, separator, path = value[2:].partition("/")
            value = "/" + path if separator else "/"
        elif not value.startswith("/"):
            value = "/" + value
        value = unquote(value.split("?", 1)[0].split("#", 1)[0])
    elif "://" in value:
        return  # The locked public contract rejects non-file transports before I/O.
    elif not value.startswith("/"):
        value = "/teaql-owned-root/" + value
    normalized = posixpath.normpath(value)
    if normalized != "/teaql-owned-root" and not normalized.startswith("/teaql-owned-root/"):
        raise ContractError("Logging destinations must remain in the owned case directory")


def corpus_inputs(path):
    corpus = checked_json(path.read_text())
    if (not isinstance(corpus, dict) or set(corpus) != {"schema", "runtime_commit", "cases"}
            or corpus["schema"] != "teaql.cpp.runtime_logging_corpus.v1" or corpus["runtime_commit"] != COMMIT
            or not isinstance(corpus["cases"], list) or not corpus["cases"]):
        raise ContractError("A nonempty exact-source logging corpus is required")
    names = []
    for case in corpus["cases"]:
        if (not isinstance(case, dict) or set(case) != {"name", "input", "setup", "process_environment"}
                or not isinstance(case["name"], str) or not case["name"].strip() or not isinstance(case["input"], dict)
                or not isinstance(case["setup"], list) or not string_map(case["process_environment"])
                or set(case["process_environment"]) - ENVIRONMENT_KEYS):
            raise ContractError("Every logging case requires an exact named owned input")
        data = case["input"]
        if not isinstance(data.get("mode", "logger"), str):
            raise ContractError("A named public logging mode is required")
        if (set(data) - {"mode", "value", "working_directory", "log_name", "log_format", "model_names", "environment", "writes"}
                or data.get("mode", "logger") not in {"size", "logger"}
                or data.get("working_directory") != "$ROOT"
                or any(value is not None and not isinstance(value, str) for key, value in data.items() if key in {"value", "log_name", "log_format"})
                or (data.get("mode") == "size" and not isinstance(data.get("value"), str))
                or ("model_names" in data and (not isinstance(data["model_names"], list) or any(not isinstance(v, str) for v in data["model_names"])))
                or (data.get("environment") is not None and not string_map(data["environment"]))
                or ("writes" in data and not isinstance(data["writes"], list))):
            raise ContractError("Invalid public logging input")
        for write in data.get("writes", []):
            if (not isinstance(write, dict) or set(write) - {"level", "event", "message", "fields"}
                    or any(not isinstance(v, str) for k, v in write.items() if k != "fields")):
                raise ContractError("Invalid public logging write")
        for item in case["setup"]:
            if not isinstance(item, dict) or not isinstance(item.get("kind"), str) or item["kind"] not in {"file", "directory", "symlink"}:
                raise ContractError("Invalid owned destination setup")
            kind = item["kind"]
            if set(item) != {"kind", "path"} | ({"content"} if kind == "file" else {"target"} if kind == "symlink" else set()):
                raise ContractError("Invalid owned destination setup fields")
            relative_path(item["path"])
            if kind == "file" and not isinstance(item["content"], str):
                raise ContractError("File setup requires text")
            if kind == "symlink":
                relative_path(item["target"])
        validate_destination(case)
        names.append(case["name"])
    if len(set(names)) != len(names):
        raise ContractError("Logging case identities must be unique")
    return corpus


def normalize_content(content):
    normalized = []
    for line in physical_lines(content):
        # Only transport-owned record fields are normalized. Business fields,
        # timestamps and language names inside safe_fields stay observable.
        if line.startswith("{") and line.endswith("\n"):
            try:
                record = checked_json(line)
            except (ContractError, ValueError):
                record = None
            if isinstance(record, dict) and isinstance(record.get("runtime"), str) and record["runtime"] in {"rust", "cpp"} and isinstance(record.get("timestamp"), str) and STAMP.fullmatch(record["timestamp"]):
                record["runtime"] = "<runtime>"
                record["timestamp"] = "<timestamp>"
                normalized.append(json.dumps(record, sort_keys=True, separators=(",", ":"), ensure_ascii=False) + "\n")
                continue
        match = re.match(r"^(\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}\.\d{3}Z)( \[TeaQL\].* runtime=)(rust|cpp)(\n)$", line)
        if match:
            line = "<timestamp>" + match[2] + "<runtime>" + match[4]
        normalized.append(line)
    return "".join(normalized)


def physical_lines(content):
    lines = content.split("\n")
    return [line + "\n" for line in lines[:-1]] + ([lines[-1]] if lines[-1] else [])


def observe(executable, case, base_environment=None):
    validate_destination(case)
    with tempfile.TemporaryDirectory(prefix="teaql_runtime_logging_case_") as directory:
        owned = Path(directory)
        for item in case["setup"]:
            target = owned / item["path"]
            target.parent.mkdir(parents=True, exist_ok=True)
            if item["kind"] == "file":
                target.write_text(item["content"])
            elif item["kind"] == "directory":
                target.mkdir()
            else:
                target.symlink_to(item["target"])

        def substitute(value):
            if isinstance(value, str):
                return value.replace("$ROOT", str(owned))
            if isinstance(value, dict):
                return {key: substitute(item) for key, item in value.items()}
            if isinstance(value, list):
                return [substitute(item) for item in value]
            return value

        env = (base_environment or os.environ).copy()
        for key in ENVIRONMENT_KEYS:
            env.pop(key, None)
        env.update(substitute(case["process_environment"]))
        completed = subprocess.run([str(executable)], input=json.dumps(substitute(case["input"])), text=True,
                                   capture_output=True, env=env, cwd=owned, timeout=40)
        lines = physical_lines(completed.stdout)
        results = [line for line in lines if line.startswith("TEAQL_PROBE_RESULT ")]
        if completed.returncode or len(results) != 1:
            raise ContractError(f"Logging probe failed for {case['name']}: {completed.stderr[-1600:]}")
        result = checked_json(results[0].removeprefix("TEAQL_PROBE_RESULT "))
        if isinstance(result, dict) and result.get("path") is not None:
            path = Path(result["path"])
            if not path.is_relative_to(owned):
                raise ContractError("The logging probe escaped its owned destination")
            result["path"] = "$ROOT/" + str(path.relative_to(owned))
        files = {}
        for path in sorted(owned.rglob("*")):
            name = str(path.relative_to(owned))
            if path.is_symlink():
                files[name] = {"kind": "symlink", "target": os.readlink(path)}
            elif path.is_dir():
                files[name] = {"kind": "directory"}
            elif path.is_file():
                files[name] = {"kind": "file", "content": normalize_content(path.read_bytes().decode("utf-8"))}
            else:
                raise ContractError("An unexpected destination object was created")
        return {"result": result, "stdout": normalize_content("".join(line for line in lines if line not in results)),
                "stderr": normalize_content(completed.stderr), "files": files}


def validate_expected(expected, corpus, corpus_path):
    required = {"schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256", "observations"}
    if (not isinstance(expected, dict) or set(expected) != required or expected["schema"] != SCHEMA
            or expected["runtime_commit"] != COMMIT or expected["corpus_sha256"] != digest(corpus_path)
            or expected["fixture_sha256"] != digest(HERE / "original_runtime_logging.rs")
            or expected["source_sha256"] != digest(ROOT / ".reference/teaql_rs_8_2_0/teaql-runtime/src/runtime_logging.rs")
            or not isinstance(expected["observations"], dict)
            or set(expected["observations"]) != {case["name"] for case in corpus["cases"]}):
        raise ContractError("Logging observations must match the complete exact-source corpus")
    for case in corpus["cases"]:
        observation = expected["observations"][case["name"]]
        if (not isinstance(observation, dict) or set(observation) != {"result", "stdout", "stderr", "files"}
                or not isinstance(observation["result"], dict) or type(observation["result"].get("ok")) is not bool
                or not isinstance(observation["stdout"], str) or not isinstance(observation["stderr"], str)
                or not isinstance(observation["files"], dict)):
            raise ContractError("Invalid logging observation shape")
        result = observation["result"]
        if case["input"].get("mode") == "size":
            if (set(result) != ({"ok", "value"} if result["ok"] else {"ok"})
                    or (result["ok"] and (type(result["value"]) is not int or not 0 < result["value"] <= 2**63 - 1))):
                raise ContractError("Invalid bounded size observation")
        elif not result["ok"]:
            if set(result) != {"ok", "error"} or result["error"] != "Runtime logging initialization failed":
                raise ContractError("Initialization exposes only its fixed error")
        elif (set(result) != {"ok", "name", "format", "path", "max_size", "max_files", "writes"}
                or not isinstance(result["name"], str) or not result["name"]
                or not isinstance(result["format"], str) or result["format"] not in {"json", "human"}
                or (result["path"] is not None and (not isinstance(result["path"], str) or not result["path"].startswith("$ROOT/")))
                or type(result["max_size"]) is not int or not 0 < result["max_size"] <= 2**63 - 1
                or type(result["max_files"]) is not int or not 0 <= result["max_files"] <= 2**31 - 1
                or not isinstance(result["writes"], list) or len(result["writes"]) != len(case["input"].get("writes", []))
                or any(type(value) is not bool for value in result["writes"])):
            raise ContractError("Invalid public logger configuration/write observation")
        if result.get("path") is not None:
            relative_path(result["path"].removeprefix("$ROOT/"))
        for path, item in observation["files"].items():
            relative_path(path)
            if not isinstance(item, dict) or not isinstance(item.get("kind"), str) or item["kind"] not in {"file", "directory", "symlink"}:
                raise ContractError("Invalid logging destination observation")
            kind = item["kind"]
            if (set(item) != {"kind"} | ({"content"} if kind == "file" else {"target"} if kind == "symlink" else set())
                    or (kind == "file" and not isinstance(item["content"], str))
                    or (kind == "symlink" and not isinstance(item["target"], str))):
                raise ContractError("Invalid logging destination observation fields")
    return expected


def validate_original_test_log(text, exit_code):
    names = re.findall(r"^test (runtime_logging::\S+) \.\.\. ", text, re.MULTILINE)
    summary = re.findall(r"test result: ok[.] (\d+) passed; (\d+) failed; (\d+) ignored;", text)
    original = ROOT / ".reference/teaql_rs_8_2_0/teaql-runtime/src/runtime_logging"
    expected = []
    for file, prefix, checksum in [
        (original / "tests.rs", "runtime_logging::tests::", "4a4ec928580b9cebbd26b8719fd980493b1ecd84a3fbd1b16358c0af75244679"),
        (original / "tests/presentations.rs", "runtime_logging::tests::presentations::", "c217c4774d674f0d534e3fdea7b8f114eb2787cfe1cc95da4e61b3af0b3185e2"),
    ]:
        if digest(file) != checksum:
            raise ContractError("Original RuntimeLogger test declarations changed")
        expected.extend(prefix + name for name in re.findall(r"#\[(?:tokio::)?test\]\s*(?:async\s+)?fn\s+(\w+)", file.read_text()))
    expected_counts = Counter(expected)
    # Two locked tests run their own unit-test executable. Their 14 nested
    # worker results are independent of the final 31-test parent summary.
    expected_counts.update({"runtime_logging::tests::process_helper": 4,
                            "runtime_logging::tests::presentations::presentation_process_worker": 10})
    if (exit_code != 0 or len(expected) != 31 or len(set(expected)) != 31
            or Counter(names) != expected_counts
            or len(re.findall(r"(?:^|\.\.\. )ok[ \t]*$", text, re.MULTILINE)) != 45
            or summary != [("1", "0", "0")] * 14 + [("31", "0", "0")]):
        raise ContractError("All 31 locked RuntimeLogger tests must run successfully without skips")
    return expected
