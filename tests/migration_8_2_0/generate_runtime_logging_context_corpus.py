#!/usr/bin/env python3
"""Public Context constructors, destination reuse and explicit logger injection."""
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"


def generate():
    cases = []

    def default(id):
        return {"op": "default", "id": id}

    def env(name, value):
        return {"op": "env", "name": name, "value": value}

    def add(name, actions, environment=None):
        cases.append({"name": name, "input": {"working_directory": "$ROOT", "actions": actions},
            "setup": [], "process_environment": environment if environment is not None else {"TEAQL_LOG_ENDPOINT": "default.log"}})

    add("eager", [default("a")])
    add("reuse", [default("a"), default("b"), {"op": "close", "id": "a"}, default("c")])
    add("replaced_context", [default("a"), default("a"), {"op": "close", "id": "a"}, {"op": "close", "id": "a"}])
    add("environment_restore", [default("a"), env("TEAQL_LOG_ENDPOINT", "other.log"), default("b"), env("TEAQL_LOG_ENDPOINT", "default.log"), default("c")])
    for variable, value in [("TEAQL_LOG_FORMAT", "json"), ("TEAQL_LOG_MAX_SIZE", "50M"),
                            ("TEAQL_LOG_MAX_FILES", "7"), ("TEAQL_DOMAIN", ""), ("TEAQL_DOMAIN", "Domain")]:
        add("key/" + variable + "/" + value, [default("a"), env(variable, value), default("b"), env(variable, None), default("c")])
    add("cwd_restore", [default("a"), {"op": "cwd", "value": "$ROOT/other"}, default("b"),
        {"op": "cwd", "value": "$ROOT"}, default("c")])
    for endpoint in ["stdout", "stderr", "-", "", "off", "file:$ROOT/url.log"]:
        add("endpoint/" + endpoint, [default("a"), default("b")], {"TEAQL_LOG_ENDPOINT": endpoint})
    for format in ["json", "human"]:
        add("injected/" + format, [{"op": "logger", "id": "l", "endpoint": "injected.log", "format": format},
            {"op": "injected", "id": "a", "logger": "l"}, {"op": "injected", "id": "b", "logger": "l"}],
            {"TEAQL_LOG_ENDPOINT": "default.log", "TEAQL_LOG_FORMAT": "debug"})
        add("scoped/" + format, [{"op": "scoped", "id": "a", "endpoint": "scoped.log", "format": format},
            {"op": "close", "id": "a"}, {"op": "scoped", "id": "b", "endpoint": "scoped.log", "format": format}],
            {"TEAQL_LOG_ENDPOINT": "default.log", "TEAQL_LOG_FORMAT": "debug"})
    for key, value in [("TEAQL_LOG_FORMAT", "debug"), ("TEAQL_LOG_MAX_SIZE", "0"),
                       ("TEAQL_LOG_MAX_FILES", "-1"), ("TEAQL_DOMAIN", "invalid/name")]:
        add("invalid/" + key, [env(key, value), default("bad"),
            {"op": "scoped", "id": "good", "endpoint": "recovery.log", "format": "json"}])
    return {"schema": "teaql.cpp.runtime_logging_context_corpus.v1", "runtime_commit": COMMIT, "cases": cases}


if __name__ == "__main__":
    (HERE / "runtime_logging_context_corpus.json").write_text(json.dumps(generate(), indent=2, ensure_ascii=False) + "\n")
