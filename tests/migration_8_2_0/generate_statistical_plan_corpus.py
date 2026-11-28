#!/usr/bin/env python3
"""Generate deterministic public Core plan inputs, never expected outcomes."""
import copy
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"


def column(name="value", **extra):
    return {"kind": "column", "name": name, **extra}


def function(name, *args, **extra):
    return {"kind": "function", "name": name, "args": list(args), **extra}


def literal(kind, value=None, **extra):
    return {"kind": "value", "literal": {"kind": kind, "value": value, **extra}}


def generate():
    cases = []

    def add(name, query, **extra):
        cases.append({"name": name, "input": {"query": copy.deepcopy(query), **extra}})

    types = ["Bool", "I64", "U64", "F64", "Decimal", "Text", "LargeText", "Json", "Date", "Timestamp", "Binary"]
    functions = ["Count", "CountDistinct", "Sum", "Avg", "Min", "Max", "Stddev", "StddevPop", "VarSamp", "VarPop", "BitAnd", "BitOr", "BitXor"]
    for kind in types:
        for name in functions:
            for wraps in [0, 1, 64, 65]:
                add(f"field/{kind}/{name}/identity_{wraps}", {"aggregate_expr": [["result", function(name, column(identity_wrap=wraps))]]}, value_type=kind)
        for transform in ["Identity", "Soundex", "Gbk"]:
            add(f"group/{kind}/{transform}", {"group_expr": [["key", function(transform, column())]], "aggregates": [["Count", "*", "n"]]}, value_type=kind)
    values = [literal("null"), literal("typed_null", type="Decimal"), literal("typed_null", type="Binary"),
              literal("i64", "-9223372036854775808"), literal("i64", "9223372036854775807"),
              literal("u64", "9223372036854775807"), literal("u64", "9223372036854775808"),
              literal("u64", "18446744073709551615"), literal("f64", "1.25"), literal("f64", "NaN"),
              literal("f64", "inf"), literal("decimal", "1.000000001"), literal("text", "SECRET-CANARY"),
              literal("bool", True), literal("json", {"private": 1}), literal("binary"), literal("list")]
    for index, value in enumerate(values):
        for name in functions:
            add(f"parameter/{index}/{name}", {"aggregate_expr": [["result", function(name, value)]]})
    for name in functions:
        for args in [[], [column(), column()], [function("Count")], [function("Gbk", column())], [column("missing")], [column("Legacy Value")]]:
            add(f"shape/{name}/{len(cases)}", {"aggregate_expr": [["result", function(name, *args)]]})
    for wraps in [0, 1, 63, 64, 65, 70]:
        add(f"outer_identity/{wraps}", {"aggregate_expr": [["result", function("Count", identity_wrap=wraps)]]})
        add(f"scalar_identity/{wraps}", {"expr": [["result", column(identity_wrap=wraps)]]})
    for alias in ["", " ", "\u3000", "id", "value", "kind", "kind.name", "quoted\"name", "line\nname"]:
        add(f"alias/{alias!r}", {"group": ["value"], "aggregate_expr": [[alias, function("Count")]]})
    for expr in [function("Count"), column("missing"), function("Identity"), function("Identity", column(), column()), function("Identity", function("Sum", column()))]:
        add(f"invalid_group/{len(cases)}", {"group_expr": [["key", expr]]})
    add("duplicate_measure", {"aggregate_expr": [["n", function("Sum", literal("i64", "3"))], ["n", function("Sum", literal("i64", "9"))]]})
    add("scalar_measure_collision", {"group_expr": [["same", column("id")]], "aggregate_expr": [["same", function("Count")]]})
    add("duplicate_dimension", {"group": ["value", "value"]})
    add("missing_metadata", {"entity": "Missing"})
    add("missing_identity", {}, metadata="no_id")

    parents = [{"entity": "Kind"}, {"entity": "Kind", "project": ["name"]}, {"entity": "Kind", "group": ["name"]},
               {"entity": "Kind", "aggregates": [["Count", "*", "n"]]},
               {"entity": "Kind", "aggregate_expr": [["n", function("Count")]]},
               {"entity": "Kind", "group": ["platform_id"], "aggregates": [["Sum", "ordinal", "n"]],
                "parents": [["platform", "platform_id", {"entity": "Platform", "group": ["name"]}]]}]
    for index, parent in enumerate(parents):
        parent = {**parent, "comment": f"parent {index}", "purpose": "independent population", "limit": 4, "offset": 1}
        for group in [[], ["kind_id"], ["capacity"]]:
            q = {"entity": "School", "group": group, "aggregates": [["Count", "*", "n"], ["Avg", "capacity", "mean"]],
                 "parents": [["kind", "kind_id", parent]], "comment": "source", "purpose": "source population", "limit": 3}
            add(f"rollup/{index}/{group}", q)
    base = {"entity": "School", "parents": [["kind", "kind_id", {"entity": "Kind", "group": ["name"]}]]}
    for metadata in ["many", "foreign", "service"]:
        add(f"rollup_invalid/{metadata}", base, metadata=metadata)
    for alias in ["kind", "kind.name"]:
        add(f"rollup_path/{alias}", {**base, "aggregates": [["Count", "*", alias]]})
    add("rollup_duplicate", {**base, "parents": base["parents"] * 2})
    add("rollup_bad_target", {**base, "parents": [["kind", "kind_id", {"entity": "Platform"}]]})
    add("rollup_bad_key", {**base, "parents": [["kind", "id", {"entity": "Kind"}]]})
    add("rollup_missing_relation", {**base, "parents": [["missing", "kind_id", {"entity": "Kind"}]]})
    add("rollup_replace_key", {**base, "group_expr": [["kind_id", column("id")]]})
    add("rollup_named_dimension", {**base, "group": ["capacity"], "expr": [["bucket", column("capacity")]]})
    for function_name in functions:
        add(f"field_aggregate/{function_name}", {"aggregates": [[function_name, "value", "n"]]})
        add(f"all_rows/{function_name}", {"aggregates": [[function_name, "*", "n"]]})
    sub = {"kind": "subquery", "query": {"entity": "Scalar", "group": ["id"]}}
    for slot in ["filter", "having", "order"]:
        add(f"graph_slot/{slot}", {slot: sub})
    add("graph_projection", {"expr": [["q", sub]]})
    for count in [1, 63, 64]:
        add(f"graph_budget/{count}", {"filter": {"kind": "and", "args": [sub] * count}})
    for depth in [63, 64, 65]:
        add(f"graph_depth/{depth}", {"filter": column(identity_wrap=depth)})
    names = [case["name"] for case in cases]
    if len(names) != len(set(names)):
        raise ValueError("Duplicate statistical case names")
    return {"schema": "teaql.cpp.statistical_plan_corpus.v1", "runtime_commit": COMMIT, "cases": cases}


if __name__ == "__main__":
    result = generate()
    (HERE / "statistical_plan_corpus.json").write_text(json.dumps(result, indent=2, ensure_ascii=False) + "\n")
    print(f"Generated {len(result['cases'])} public Core statistical inputs")
