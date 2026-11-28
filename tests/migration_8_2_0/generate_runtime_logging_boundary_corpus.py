#!/usr/bin/env python3
"""Additional public logger boundaries without modifying the first 266 inputs."""
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"


def generate():
    cases = []

    def add(name, endpoint="events.log", format="json", setup=()):
        cases.append({"name": name, "input": {"working_directory": "$ROOT", "log_format": format,
            "environment": {"TEAQL_LOG_ENDPOINT": endpoint, "TEAQL_LOG_MAX_FILES": "0", "TEAQL_LOG_MAX_SIZE": "1"}},
            "setup": list(setup), "process_environment": {}})

    endpoints = [
        "file:$ROOT/plain.log", "file://$ROOT/double.log", "file://localhost$ROOT/local.log",
        "file://%6cocalhost$ROOT/encoded-host.log", "file://localHost.$ROOT/trailing-host.log",
        "file://127.0.0.1$ROOT/ip.log", "file://[::1]$ROOT/ipv6.log", "file://user:pass@localhost$ROOT/user.log",
        "file://localhost:$ROOT/port.log", "file:$ROOT/a/../file.log", "file:$ROOT/a/%2e%2e/file.log",
        "file:$ROOT/a/.%2e/file.log", "file:$ROOT/a/%2e./file.log", "file:$ROOT/a/%2E%2E/file.log",
        "file:$ROOT/a/./file.log", "file:$ROOT/a/%2e/file.log", "file:$ROOT/a//../file.log",
        "file:$ROOT/a/.hidden/file.log", "file:$ROOT/a/%2e%2ehidden/file.log",
        "file:$ROOT/a%2Fb/file.log", "file:$ROOT/a%2fb/file.log", "file:$ROOT/a%5Cb/file.log",
        "file:$ROOT/a/%252e%252e/file.log", "file:$ROOT/a%20b.log", "file:$ROOT/a b.log",
        "file:$ROOT/a%23b.log", "file:$ROOT/a%3fb.log", "file:$ROOT/a%25b.log",
        "file:$ROOT/a%zzb.log", "file:$ROOT/a%.log", "file:$ROOT/a%2.log",
        "file:$ROOT/%E4%B8%9A%E5%8A%A1.log", "file:$ROOT/业务.log", "file:$ROOT/a\tb.log",
        "file:$ROOT/a\nb.log", "file:$ROOT/a\rb.log", "file:$ROOT/a\u0001b.log",
        "file:$ROOT/a.log ", "file:$ROOT/a.log\u0001", "file:$ROOT/a.log%20",
        "file:$ROOT/a.log?", "file:$ROOT/a.log#", "file:$ROOT/a.log?x#y",
        "file:$ROOT/terminal/", "file:$ROOT/terminal/.", "file:$ROOT/terminal/%2e",
        "file:$ROOT/interior/../terminal/.", "file:$ROOT/back\\slash.log", "file:$ROOT/a/%00/file.log",
        "nested/./file.log", "nested//file.log", "nested/file.log/", "nested/file.log/.", "nested/..",
        "$ROOT/terminal/", "$ROOT/terminal/.", "$ROOT/terminal/..", "$ROOT/.hidden.log",
    ]
    # The last parent-only path would lock a sibling of the case directory.
    # Test rejection in gate controls, never invoke a provider for that input.
    endpoints.remove("$ROOT/terminal/..")
    endpoints.remove("nested/..")
    for index, endpoint in enumerate(endpoints):
        add(f"uri/{index}", endpoint)

    timestamps = [
        "2024-02-29T01:02:03Z", "2023-02-29T01:02:03Z", "2024-02-30T01:02:03Z",
        "2024-02-29t01:02:03z", "2024-02-29T01:02:03+00:00", "2024-02-29T01:02:03-00:00",
        "2024-02-29T01:02:03−00:00", "2024-02-29T01:02:03+00:01", "2024-02-29T01:02:03-00:01",
        "2024-02-29T01:02:03.1Z", "2024-02-29T01:02:03.12345678901234567890123456789Z",
        "2024-02-29T01:02:03.Z", "2024-02-29T01:02:03,1Z", "2024-02-29T01:02:03+0000",
        "2024-02-29T01:02:03+00", "2024-02-29T01:02:03+0:00", "2024-02-29T1:02:03Z",
        "2024-02-29T01:2:03Z", "2024-02-29T01:02:3Z", "2024-02-29T24:00:00Z",
        "2024-02-29T23:60:00Z", "2024-02-29T01:02:60Z", "2024-02-29T23:59:60.5Z",
        "2024-02-29T23:59:61Z", "0000-01-01T00:00:00Z", "9999-12-31T23:59:59Z",
        "+10000-01-01T00:00:00Z", "-0001-01-01T00:00:00Z", "2024-2-29T01:02:03Z",
        "2024-02-9T01:02:03Z", "2024-02-29T01:02:03Zextra", "2024-02-29 01:02:03Z",
    ]
    valid_header = "2024-02-29T01:02:03Z [TeaQL][external][INFO] external.event runtime=external"

    def existing(name, format, content):
        add(name, format=format, setup=[{"kind": "file", "path": "events.log", "content": content},
            {"kind": "file", "path": "events.log.9", "content": "Foreign archive retained on presentation failure\n"}])

    for index, timestamp in enumerate(timestamps):
        existing(f"rfc3339/{index}", "human", timestamp + " [TeaQL][external][INFO] external.event runtime=external\n  Existing\n")
    for index, suffix in enumerate(["", "runtime=", "runtime=external", "runtime=two words", "runtime=two\u00a0words",
                                    "runtime=two\u2003words", "runtime=two\u200bwords", "runtime=x\t", "runtime=x\u007f",
                                    "runtime=x\u0085", "runtime=x\u2028", "runtime=x\u2029"]):
        existing(f"header_runtime/{index}", "human", valid_header.rsplit("runtime=", 1)[0] + suffix + "\n")
    for index, header in enumerate([valid_header, valid_header.replace("[INFO]", "[DEBUG]"),
            valid_header.replace("[INFO]", "[WARN]"), valid_header.replace("[INFO]", "[ERROR]"),
            valid_header.replace("[TeaQL]", "[teaql]"), valid_header + "\r", " " + valid_header,
            valid_header.replace("external.event", "external\u0001event"),
            valid_header.replace("external.event", "external\u200bevent"),
            valid_header.replace("[external]", "[e\\x]"), valid_header.rstrip("external") + "rust"]):
        existing(f"header_shape/{index}", "human", header + "\n")

    valid = {"timestamp": "external", "level": "INFO", "log_name": "external", "runtime": "external", "event": "external", "message": "Existing"}
    json_inputs = [json.dumps(valid), json.dumps(valid) + "\r", "\ufeff" + json.dumps(valid),
                   "[]", "null", "true", "42", '"string"', json.dumps(valid).replace('"INFO"', '"DEBUG"'),
                   json.dumps(valid)[:-1] + ', "level": "WARN"}', json.dumps(valid)[:-1] + ', "level": "DEBUG"}',
                   "\u00a0" + json.dumps(valid), "\t" + json.dumps(valid) + " ", json.dumps(valid) + " trailing"]
    for field in valid:
        for value in [None, 42, {}, ""]:
            json_inputs.append(json.dumps({**valid, field: value}))
    for index, content in enumerate(json_inputs):
        existing(f"json_header/{index}", "json", content + "\n")
    return {"schema": "teaql.cpp.runtime_logging_corpus.v1", "runtime_commit": COMMIT, "cases": cases}


if __name__ == "__main__":
    (HERE / "runtime_logging_boundary_corpus.json").write_text(json.dumps(generate(), indent=2, ensure_ascii=False) + "\n")
