#!/usr/bin/env python3
"""Exercise the same query inputs through four real SQL executor paths."""
import json
from pathlib import Path

from generate_statistical_sql_corpus import generate as sql_inputs

HERE = Path(__file__).resolve().parent


def generate():
    base = sql_inputs()
    cases = []
    for case in base["cases"]:
        if case["input"].get("execute") is False or case["input"].get("mode") == "empty":
            continue
        for execution in ["list", "stream", "transaction", "transaction_stream"]:
            cases.append({"name": execution + "/" + case["name"],
                          "input": {**case["input"], "execution": execution, "capture": True}})
    for execution in ["list", "stream", "transaction", "transaction_stream"]:
        for mode in ["layered", "global", "multihop", "ordinary"]:
            cases.append({"name": execution + "/uncaptured/" + mode,
                          "input": {"execution": execution, "mode": mode}})
        for route in ["other", "", "default"]:
            cases.append({"name": execution + "/route/" + repr(route),
                          "input": {"execution": execution, "parent_route": route, "capture": True}})
        cases.append({"name": execution + "/missing_population",
                      "input": {"execution": execution, "unknown_parent": True, "capture": True}})
    for execution in ["stream", "transaction_stream"]:
        for mode in ["layered", "global"]:
            cases.append({"name": execution + "/early/" + mode,
                          "input": {"execution": execution, "mode": mode, "extra": True,
                                    "capture": True, "early": True}})
    names = [case["name"] for case in cases]
    if len(set(names)) != len(names):
        raise ValueError("Duplicate execution case identity")
    return {"schema": "teaql.cpp.statistical_execution_corpus.v1",
            "runtime_commit": base["runtime_commit"], "cases": cases}


if __name__ == "__main__":
    corpus = generate()
    (HERE / "statistical_execution_corpus.json").write_text(json.dumps(corpus, indent=2) + "\n")
    print(f"Generated {len(corpus['cases'])} SQL executor inputs")
