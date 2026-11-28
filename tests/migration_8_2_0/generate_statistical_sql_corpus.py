#!/usr/bin/env python3
"""Deterministic SQL-plan inputs; expected SQL and rows come only from Rust."""
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent


def generate():
    cases = []

    def add(name, **input):
        cases.append({"name": name, "input": input})

    for mode in ["layered", "global", "multihop", "ordinary"]:
        add(mode, mode=mode)
        add(mode + "/extra", mode=mode, extra=True)
        add(mode + "/null", mode=mode, null_label=True)
        add(mode + "/literal", mode=mode, literal_root=3, literal_parent=7)
    for source in [-1, 100, 799, 800, 1000]:
        for parent in [0, 1, 2, 10]:
            for extra in [False, True]:
                add(f"populations/{source}/{parent}/{extra}", source_gt=source, parent_gt=parent, extra=extra)
    for order in ["label", "ranks", "types"]:
        for having in [-1, 0, 1, 2]:
            add(f"parent/{order}/{having}", extra=True, parent_order=order, parent_having=having, parent_limit=1)
    for order in ["mean", "schools", "total"]:
        for offset in [0, 1, 2]:
            add(f"root/{order}/{offset}", extra=True, root_order=order, root_offset=offset, root_limit=1)
    for having in [0, 3, 5]:
        add(f"root/having/{having}", extra=True, root_having=having, root_order="mean", root_limit=1)
    for limit in [0, 1, 2]:
        add(f"parent/limit/{limit}", extra=True, parent_order="label", parent_limit=limit)
    for threshold in [0, 1, 3, 4, 5]:
        for negative in [False, True]:
            add(f"membership/{threshold}/{negative}", nested=threshold, negative=negative)
    for column in [False, True]:
        add(f"membership/descriptor/{column}", nested=1, tampered=column)
    for mode in ["layered", "ordinary"]:
        add(mode + "/unselected_order", mode=mode, bad_order=True)
        add(mode + "/gbk", mode=mode, gbk=True)
    for shape in ["partition", "raw", "projection"]:
        add("shape/" + shape, shape=shape)
    add("ambiguous_order", ambiguous=True)
    add("named_dimension", named_dimension=True)
    add("literal_measure_order", literal_root=3, root_order="literal")
    add("source_mask", mask_source=True, source_gt=700)
    add("parent_mask", mask_parent=True, parent_gt=0)
    add("empty_plan", mode="empty")
    for function in ["CountDistinct", "Stddev", "StddevPop", "VarSamp", "VarPop", "BitAnd", "BitOr", "BitXor"]:
        add("compile_only/" + function, extra_function=function, execute=False)
    names = [case["name"] for case in cases]
    if len(names) != len(set(names)):
        raise ValueError("Duplicate SQL case identity")
    return {"schema": "teaql.cpp.statistical_sql_corpus.v1",
            "runtime_commit": "ebbc6c3ef3f241e4f35f4db997944fe31853cc51", "cases": cases}


if __name__ == "__main__":
    corpus = generate()
    (HERE / "statistical_sql_corpus.json").write_text(json.dumps(corpus, indent=2) + "\n")
    print(f"Generated {len(corpus['cases'])} SQL-plan inputs")
