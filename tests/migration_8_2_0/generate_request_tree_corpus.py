#!/usr/bin/env python3
"""Deterministic request-header observations; outcomes come from locked Rust."""
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent


def generate():
    cases = []
    kinds = ["NamedCount", "Facet", "RelationCount", "RelationSelect", "Aggregate", "Pagination"]
    shapes = ["none", "one", "repeated", "siblings", "operations", "separate_roots", "nested"]
    aliases = [None, "", "orders", 'quote"slash\\line\n', "中🙂", "\u0000\u001b", "e\u0301"]
    for kind in kinds:
        for shape in shapes:
            for native in [False, True]:
                for index, alias in enumerate(aliases):
                    value = {"kind": kind, "shape": shape, "relation": "order_lines"}
                    if native:
                        value["method"] = "rollUpToKind2"
                    if alias is not None:
                        value["alias"] = alias
                    cases.append({"name": f"{kind}/{shape}/{native}/{index}", "input": value})
    for method in ["", "9count", "with-name", "method()", "order.lines", "x y", "方法", "_", "A0_b"]:
        cases.append({"name": "method/" + repr(method), "input": {"method": method}})
    for key in ["comment", "purpose", "local_comment"]:
        for index, value in enumerate(["", " \t\n", "\u3000", "Business operation", "业务条件🙂"]):
            cases.append({"name": f"intent/{key}/{index}", "input": {key: value}})
    for depth in [0, 1, 3, 8, 32, 64]:
        cases.append({"name": f"depth/{depth}", "input": {"shape": "nested", "depth": depth,
                                                         "method": "groupByKind", "local_comment": "Group business objects"}})
    if len({case["name"] for case in cases}) != len(cases):
        raise ValueError("Duplicate request-tree input identity")
    return {"schema": "teaql.cpp.request_tree_corpus.v1",
            "runtime_commit": "ebbc6c3ef3f241e4f35f4db997944fe31853cc51", "cases": cases}


if __name__ == "__main__":
    corpus = generate()
    (HERE / "request_tree_corpus.json").write_text(json.dumps(corpus, ensure_ascii=False, indent=2) + "\n")
    print(f"Generated {len(corpus['cases'])} request-tree inputs")
