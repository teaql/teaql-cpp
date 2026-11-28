#!/usr/bin/env python3
"""Bounded public SQL-metadata routing and audit delivery observations."""
import itertools
import json
from pathlib import Path


def generate():
    cases = []

    def add(name, **changes):
        value = {"working_directory": "$ROOT", "mode": "sql", "format": "json", "logging": True,
                 "diagnostics": False, "correlation": True, "ancestry": True, "lineage": True,
                 "outcome": "success", "operation": 0, "failure": False, "debug": False, "reject": False}
        value.update(changes)
        cases.append({"name": name, "input": value, "setup": [], "process_environment": {}})

    for format, outcome in itertools.product(["json", "human"], ["success", "failure", "cancelled", "unknown"]):
        add("sql/" + format + "/" + outcome, format=format, outcome=outcome)
    for logging, diagnostics, correlation, ancestry in itertools.product([False, True], repeat=4):
        add("sql/switches/" + "".join(str(int(v)) for v in [logging, diagnostics, correlation, ancestry]),
            logging=logging, diagnostics=diagnostics, correlation=correlation, ancestry=ancestry)
    for operation in range(7):
        add("sql/operation/" + str(operation), operation=operation)
    for ancestry in [False, True]:
        add("sql/no_lineage/" + str(int(ancestry)), lineage=False, ancestry=ancestry)
    for format in ["json", "human"]:
        add("sql/output_failure/" + format, failure=True, diagnostics=True, format=format)
    for format, debug, reject in itertools.product(["json", "human"], [False, True], [False, True]):
        add("audit/" + format + "/" + str(int(debug)) + str(int(reject)),
            mode="audit", format=format, debug=debug, reject=reject)
    for format in ["json", "human"]:
        add("audit/output_failure/" + format, mode="audit", failure=True, format=format)
    return {"schema": "teaql.cpp.runtime_logging_routing_corpus.v1", "runtime_commit": "ebbc6c3ef3f241e4f35f4db997944fe31853cc51", "cases": cases}


if __name__ == "__main__":
    Path(__file__).with_name("runtime_logging_routing_corpus.json").write_text(json.dumps(generate(), indent=2) + "\n")
