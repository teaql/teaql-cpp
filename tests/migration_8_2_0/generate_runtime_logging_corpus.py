#!/usr/bin/env python3
"""Generate public configuration, presentation and destination observations."""
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"


def generate():
    cases = []

    def add(name, data, setup=(), process_environment=None):
        data = {"working_directory": "$ROOT", "environment": {"TEAQL_LOG_ENDPOINT": "events.log"}, **data}
        cases.append({"name": name, "input": data, "setup": list(setup),
                      "process_environment": process_environment or {}})

    sizes = ["", "0", "1", "0001", "1K", "2kb", "3 M", "4mb", "5G", "6gB", "7B", "8 k b",
             " 9 K ", "\u200310\u00a0mB\u3000", "+1", "-1", "1.5M", "1e3", "1T", "1KiB",
             "１２", "1\nK", "1\u200bK", "18446744073709551615", "18446744073709551616",
             "9223372036854775807", "9223372036854775808", "8589934591G", "8589934592G",
             "9007199254740991K", "9007199254740992K", "8796093022207M", "8796093022208M"]
    for index, value in enumerate(sizes):
        add(f"size/{index}", {"mode": "size", "value": value})
        add(f"configured_size/{index}", {"environment": {"TEAQL_LOG_ENDPOINT": "events.log", "TEAQL_LOG_MAX_SIZE": value}})
    names = ["teaql", "Orders", "业务", "école", "a.b", " leading", "", ".", "..", "tail.", "tail ",
             "CON", "con.txt", "PrN", "AUX", "NUL.any", "COM1", "com9.log", "LPT1", "lpt9",
             "COM0", "COM10", "LPT0", "LPT10", "CONsole", "a/b", "a\\b", "a:b", "a?b", "a*b",
             'a"b', "a<b", "a>b", "a|b", "line\nname", "\u007f", "\u0085", "a\u2028b", "a\u2029b"]
    names += ["a" + chr(code) + "b" for code in range(32)]
    for index, name in enumerate(names):
        add(f"name/{index}", {"log_name": name})
    for index, data in enumerate([
        {"environment": {}}, {"model_names": ["School"], "environment": {}},
        {"model_names": ["School", "Order"], "environment": {}},
        {"model_names": ["School"], "environment": {"TEAQL_DOMAIN": "Domain"}},
        {"log_name": "Explicit", "model_names": ["School"], "environment": {"TEAQL_DOMAIN": "Domain"}},
        {"model_names": ["School"], "environment": {"TEAQL_DOMAIN": ""}},
        {"log_name": "", "environment": {"TEAQL_DOMAIN": "Domain"}},
        {"model_names": [""], "environment": {}},
        {"environment": None}, {"environment": {}, "log_format": "json"},
    ]):
        add(f"precedence/{index}", data, process_environment={"TEAQL_DOMAIN": "Process", "TEAQL_LOG_ENDPOINT": "process.log", "TEAQL_LOG_FORMAT": "human"})
    for index, value in enumerate(["json", "human", "", "JSON", "debug", " json", "human\n"]):
        add(f"format/{index}", {"log_format": value})
        add(f"env_format/{index}", {"environment": {"TEAQL_LOG_ENDPOINT": "events.log", "TEAQL_LOG_FORMAT": value}})
    for index, value in enumerate(["0", "1", "7", "0007", "2147483647", "2147483648", "4294967295", "4294967296", "", " 1", "1 ", "+1", "-1", "1.0", "１"]):
        add(f"retention/{index}", {"environment": {"TEAQL_LOG_ENDPOINT": "events.log", "TEAQL_LOG_MAX_FILES": value}})
    endpoints = ["", "stdout", "stderr", "-", "off", "events.log", "nested/path/events.log", "$ROOT/absolute.log",
                 "file:$ROOT/file.log", "file://$ROOT/file.log", "file://localhost$ROOT/file.log",
                 "file://LOCALHOST$ROOT/file.log", "file://remote$ROOT/file.log", "file://user@localhost$ROOT/file.log",
                 "file://localhost:80$ROOT/file.log", "file:$ROOT/space%20name.log", "file:$ROOT/percent%25name.log",
                 "file:$ROOT/literal%zz.log", "file:$ROOT/nul%00name.log", "file:$ROOT/a/../dot.log",
                 "file:$ROOT/a/%2e%2e/dot.log", "file:$ROOT/file.log?query", "file:$ROOT/file.log#fragment",
                 "https://example.invalid/log", "ftp://example.invalid/log", "$ROOT/directory/", "events.log\u0000suffix"]
    for index, endpoint in enumerate(endpoints):
        add(f"endpoint/{index}", {"environment": {"TEAQL_LOG_ENDPOINT": endpoint}})
    fields = {"category": "QUERY", "outcome": "success", "n": 7, "fraction": 1.5, "nil": None,
              "array": ["a", True, 9], "object": {"z": "value", "a": 1},
              "sql": "SELECT \"name\"\nFROM \"school\"\n", "a\nkey": "a\\b\t\u2028\u2029\u0085",
              "timestamp": "spoof", "level": "SPOOF", "log_name": "spoof", "runtime": "spoof", "event": "spoof", "message": "spoof"}
    writes = [{"level": level, "event": "probe\\event\n\u2028", "message": "Safe\tmessage\\\u0085", "fields": fields}
              for level in ["INFO", "WARN", "ERROR", "DEBUG", "info", "", " INFO"]]
    for format in ["json", "human"]:
        for destination in ["events.log", "stdout", "stderr", "-"]:
            add(f"presentation/{format}/{destination}", {"log_format": format, "writes": writes,
                "environment": {"TEAQL_LOG_ENDPOINT": destination}})
        for index, extra in enumerate([None, True, 7, "scalar", [1, 2], {}]):
            add(f"scalar_fields/{format}/{index}", {"log_format": format, "writes": [{"fields": extra}]})
        for retention in [0, 1, 2, 7]:
            add(f"rotation/{format}/{retention}", {"log_format": format, "writes": writes[:3],
                "environment": {"TEAQL_LOG_ENDPOINT": "events.log", "TEAQL_LOG_MAX_SIZE": "1", "TEAQL_LOG_MAX_FILES": str(retention)}})
    valid = json.dumps({"timestamp": "2020-01-01T00:00:00Z", "level": "INFO", "log_name": "external",
                        "runtime": "external", "event": "external.start", "message": "Existing"}, separators=(",", ":")) + "\n"
    human = "2020-01-01T00:00:00Z [TeaQL][external][INFO] external.start runtime=external\n  Existing\n"
    for format in ["json", "human"]:
        for index, content in enumerate(["garbage\n", "{}\n", valid, human, valid.rstrip("\n"), "", valid.replace('"INFO"', '"DEBUG"')]):
            add(f"existing/{format}/{index}", {"log_format": format,
                "environment": {"TEAQL_LOG_ENDPOINT": "events.log", "TEAQL_LOG_MAX_SIZE": "1", "TEAQL_LOG_MAX_FILES": "0"}},
                [{"kind": "file", "path": "events.log", "content": content}, {"kind": "file", "path": "events.log.9", "content": "retain-on-error\n"}])
    for suffix in ["0", "01", "old", "1", "9", "4294967295", "4294967296"]:
        for kind in ["file", "directory", "symlink"]:
            item = {"kind": kind, "path": "events.log." + suffix}
            if kind == "file":
                item["content"] = "archive\n"
            if kind == "symlink":
                item["target"] = "foreign"
            add(f"archive/{suffix}/{kind}", {"environment": {"TEAQL_LOG_ENDPOINT": "events.log", "TEAQL_LOG_MAX_FILES": "0"}}, [item])
    return {"schema": "teaql.cpp.runtime_logging_corpus.v1", "runtime_commit": COMMIT, "cases": cases}


if __name__ == "__main__":
    (HERE / "runtime_logging_corpus.json").write_text(json.dumps(generate(), indent=2, ensure_ascii=False) + "\n")
