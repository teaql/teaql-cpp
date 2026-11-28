#!/usr/bin/env python3
"""Observe direct public logger assignments and their subsequent effects."""
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"


def generate():
    cases = []

    def set_value(op, value):
        return {"op": op, "value": value}

    def write():
        return {"op": "write", "fields": {"category": "QUERY", "outcome": "success"}}

    def add(name, actions, endpoint="events.log", format="json", setup=()):
        cases.append({"name": name, "input": {"working_directory": "$ROOT", "log_format": format,
            "environment": {"TEAQL_LOG_ENDPOINT": endpoint}, "actions": actions}, "setup": list(setup), "process_environment": {}})

    for format in ["json", "human"]:
        for index, name in enumerate(["Next", "", "CON", "a/b", "a\nb", "a\tb", "a\u0000b", "业务", "a\u2028b", "n" * 512]):
            add(f"name/{format}/{index}", [set_value("name", name), write(), {"op": "snapshot"}], format=format)
        for index, value in enumerate([0, 1, 100, 1024, 2**63 - 1, 2**63, 2**64 - 1]):
            add(f"size/{format}/{index}", [set_value("size", value), write(), write()], format=format)
        for index, value in enumerate([0, 1, 2, 7, 2**31 - 1, 2**31, 2**32 - 1]):
            add(f"files/{format}/{index}", [set_value("size", 1), set_value("files", value), write(), write(), write()], format=format)
        for index, value in enumerate(["json", "human", "", "JSON", "other", "human\n"]):
            add(f"format/{format}/{index}", [set_value("format", value), set_value("files", 0), write(),
                set_value("path", "$ROOT/fresh.log"), write(), write()], format=format,
                setup=[{"kind": "file", "path": "events.log.3", "content": "Existing archive\n"}])
        for index, destination in enumerate(["$ROOT/next.log", "relative.log", "$ROOT/missing/next.log",
                "$ROOT/victim\u0000suffix", "victim\u0000suffix", "$ROOT/directory", "file:$ROOT/literal.log"]):
            add(f"path/{format}/{index}", [set_value("path", destination), write(), {"op": "snapshot"},
                set_value("path", "$ROOT/recovered.log"), write()], format=format,
                setup=[{"kind": "file", "path": "victim", "content": "Do not truncate this file\n"},
                       {"kind": "directory", "path": "directory"}])
        for endpoint in ["events.log", "stdout", "stderr", "-"]:
            add(f"console/{format}/{endpoint}", [set_value("path", None), write(),
                set_value("path", "$ROOT/temporary.log"), write(), set_value("path", None), write()],
                endpoint=endpoint, format=format)
        add(f"combined/{format}", [set_value("name", "Next"), set_value("size", 0), set_value("files", 1),
            write(), set_value("path", "$ROOT/other.log"), set_value("format", "human" if format == "json" else "json"),
            write(), set_value("files", 0), write(), set_value("name", "Final"), write()], format=format)
    return {"schema": "teaql.cpp.runtime_logging_reconfiguration_corpus.v1", "runtime_commit": COMMIT, "cases": cases}


if __name__ == "__main__":
    (HERE / "runtime_logging_reconfiguration_corpus.json").write_text(json.dumps(generate(), indent=2, ensure_ascii=False) + "\n")
