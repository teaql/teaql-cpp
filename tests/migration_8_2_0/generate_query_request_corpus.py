#!/usr/bin/env python3
"""Create exact-source public QueryRequest and binding observations."""
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def generate():
    commit = json.loads((ROOT / "migration_targets.lock.json").read_text())["runtime"]["commit"]
    cases = []

    def add(name, **values):
        cases.append({"name": name, "input": values})

    aliases = ["total", "", 'quoted"\\alias\n', "vertical\vtab", "types/学校", "😀", "x" * 257]
    kinds = ["NamedCount", "Facet", "RelationCount", "RelationSelect", "Aggregate", "Pagination"]
    for action in ["derive", "operation"]:
        for kind in kinds:
            for native in [False, True]:
                for index, alias in enumerate(aliases):
                    values = {"action": action, "kind": kind, "alias": alias,
                              "relation": "kind", "local_comment": "Read visible types",
                              "supplied_operation": True}
                    if native:
                        values["method"] = "select_kind_with"
                    add(f"{action}_{kind}_{int(native)}_{index}", **values)
    for action in ["root", "derive", "operation"]:
        for debug in [False, True]:
            for metadata in [False, True]:
                add(f"{action}_flags_{int(debug)}_{int(metadata)}", action=action,
                    debug=debug, metadata=metadata)
    for comment in ["", " \n ", "\u0085", "\u2003"]:
        add(f"blank_root_{len(cases)}", comment=comment)
        add(f"blank_child_{len(cases)}", action="derive", local_comment=comment)
    for purpose in ["", " \t", "\u0085"]:
        add(f"blank_purpose_{len(cases)}", purpose=purpose)
    for method in ["", "bad-method", "1bad", "bad method", "非ASCII"]:
        add(f"invalid_method_{len(cases)}", action="operation", method=method)
    for action in ["root", "derive", "operation", "recapture", "rebind_intent"]:
        add(action + "_prefixes", action=action, comment="what: load schools",
            purpose="why: render schools", local_comment="what: read types")
    for action in ["derive", "operation", "rebind_intent"]:
        add(action + "_long_context_strings", action=action, comment="r" * 1025,
            purpose="p" * 513, local_comment="c" * 769)
    return {"schema": "teaql.cpp.query_request_corpus.v1", "runtime_commit": commit, "cases": cases}


if __name__ == "__main__":
    value = generate()
    (HERE / "query_request_corpus.json").write_text(json.dumps(value, ensure_ascii=False, indent=2) + "\n")
    print(f"Generated {len(value['cases'])} QueryRequest inputs")
