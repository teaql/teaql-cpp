#!/usr/bin/env python3
"""Retain deterministic public row-engine inputs, independent of either result."""

import base64
import itertools
import json
from pathlib import Path
import random


def value(kind, data=None, **options):
    result = {"kind": kind}
    if kind not in ("null", "typed_null"):
        result["value"] = str(data) if kind in ("i64", "u64", "decimal", "f64", "timestamp") else data
    result.update(options)
    return result


def literal(item):
    return {"kind": "value", "literal": item}


def comparison(field, op, item):
    return {"kind": "binary", "op": op,
            "args": [{"kind": "column", "name": field}, literal(item)]}


def corpus():
    cases = []

    def query(name, values, function="sum", **specification):
        rows = [[["amount", item]] for item in values]
        add(name, {"op": "query", "query": {"aggregates": [[function, "amount", "total"]], **specification}, "rows": rows})

    def add(name, input):
        cases.append({"name": name, "input": input})

    maximum = (1 << 96) - 1
    limits = {"i64": [-(1 << 63), -(1 << 53) - 1, -1, 0, 1, (1 << 53) + 1, (1 << 63) - 1],
              "u64": [0, 1, (1 << 53) + 1, (1 << 63), (1 << 64) - 1]}
    for kind, numbers in limits.items():
        for index, number in enumerate(numbers):
            query(f"{kind}_single_{index}", [value(kind, number)])
        for index, (first, second) in enumerate(itertools.product(numbers, repeat=2)):
            query(f"{kind}_pair_{index}", [value(kind, first), value(kind, second)])
    for index, numbers in enumerate(itertools.permutations([-(1 << 63), 1, (1 << 63) - 1])):
        query(f"signed_cancellation_{index}", [value("i64", number) for number in numbers])
    for index, numbers in enumerate(itertools.permutations([str(maximum), "0.1", str(-maximum)])):
        query(f"decimal_cancellation_{index}", [value("decimal", number) for number in numbers])
    decimals = ["0", "0.00", "-0.00", "1.20", "-1.2", "0.0000000000000000000000000001",
                str(maximum), str(-maximum), "7922816251426433759354395033.5", "9007199254740993"]
    for index, numbers in enumerate(itertools.product(decimals, repeat=2)):
        query(f"decimal_pair_{index}", [value("decimal", number) for number in numbers])
    for index, scale in enumerate([0, 1, 2, 28, 29, 30, 31, 32, 64, 128, 255]):
        for start in ("0.1", "1", "0", "-0.1"):
            query(f"extended_scale_{index}_{start}", [value("decimal", start, rescale=scale)])
        query(f"extended_cancel_{index}", [value("decimal", "0.1", rescale=scale),
              value("decimal", "-0.1", rescale=scale)])
    invalid = [value("null"), value("typed_null"), value("text", "sensitive input canary"),
               value("bool", True), value("bool", False), value("json", {"secret": "canary"}),
               value("date", "2026-11-24"), value("timestamp", "1"), value("list", []),
               value("object", {}), value("binary", base64.b64encode(b"secret\x00canary").decode())]
    for index, item in enumerate(invalid):
        for prefix, values in (("single", [item]), ("exact", [value("i64", "1"), item]),
                               ("float", [value("f64", "1"), item])):
            query(f"input_{prefix}_{index}", values)
    for index, values in enumerate([
            [value("f64", "inf")], [value("f64", "-inf")], [value("f64", "NaN")],
            [value("i64", 1), value("f64", "NaN")], [value("f64", "1"), value("i64", 1)],
            [value("u64", 0), value("f64", "0")], [value("decimal", "0.0"), value("f64", "-0")],
            [value("f64", "1.7976931348623157e308")] * 2 + [value("f64", "-1.7976931348623157e308")],
            [value("f64", "-0")], [value("f64", "0.1"), value("f64", "0.2")]]):
        query(f"floating_domain_{index}", values)
    for function in ("sum", "count", "distinct", "avg", "min", "max", "stddev", "stddev_pop",
                     "var_samp", "var_pop", "bit_and", "bit_or", "bit_xor"):
        query(f"empty_{function}", [], function)
        query(f"all_null_{function}", [value("null")], function)
        query(f"typed_null_{function}", [value("typed_null")], function)
        query(f"ordinary_{function}", [value("i64", 2), value("i64", 3)], function)
    distinct_values = [value("i64", 1), value("u64", 1), value("decimal", "1.00"),
        value("decimal", "1.0"), value("i64", 9007199254740992), value("i64", 9007199254740993),
        value("f64", "0"), value("f64", "-0"), value("f64", "1"), value("f64", "NaN"),
        value("f64", "NaN"), value("text", "1"), *invalid]
    query("distinct_all_domains", distinct_values, "distinct")
    query("distinct_nested", [value("list", [value("i64", 1)]), value("list", [value("u64", 1)]),
                              value("list", [value("i64", 1)])], "distinct")

    rows = [[["amount", value("i64", amount)], ["group", value("text", group)]]
            for group, amounts in (("A", [4, 6]), ("B", [8, 12]), ("C", [10, 20]), ("D", [1]))
            for amount in amounts]
    for index, (offset, limit, descending, threshold) in enumerate(itertools.product(
            (0, 1, 10), (None, 0, 1, 2), (False, True), (0, 15))):
        add(f"aggregate_pipeline_{index}", {"op": "query", "rows": rows,
            "query": {"aggregates": [["sum", "amount", "total"], ["count", "*", "count"]],
                      "groups": ["group"], "having": comparison("total", 3, value("i64", threshold)),
                      "order": [["total", descending]], "slice": [offset, limit], "projection": ["absent"]}})
    invalid_rows = [rows[0], [["amount", value("text", "hidden canary")], ["group", value("text", "Z")]]]
    for index, specification in enumerate(({}, {"slice": [0, 0]}, {"having": literal(value("bool", False))},
            {"filter": comparison("group", 0, value("text", "A")), "slice": [0, 0]})):
        add(f"error_not_hidden_{index}", {"op": "query", "rows": invalid_rows,
            "query": {"groups": ["group"], "aggregates": [["sum", "amount", "total"]], **specification}})
    add("empty_grouped", {"op": "query", "rows": [], "query": {
        "groups": ["group"], "aggregates": [["sum", "amount", "total"]]}})
    add("missing_sum_field", {"op": "query", "rows": [[[]][:0]], "query": {
        "aggregates": [["sum", "amount", "total"]]}})
    for index, (first, second) in enumerate(itertools.product(
            [value("decimal", "9007199254740993"), value("i64", 9007199254740992),
             value("u64", 9007199254740994), value("decimal", "18446744073709551615")], repeat=2)):
        for operator in range(6):
            add(f"exact_compare_{index}_{operator}", {"op": "eval", "row": [["amount", first]],
                "expr": comparison("amount", operator, second)})
    for index, inner in enumerate((literal(value("bool", True)), literal(value("i64", 7)),
                                  {"kind": "column", "name": "missing"})):
        for depth in range(4):
            expr = inner
            for _ in range(depth):
                expr = {"kind": "identity", "args": [expr]}
            add(f"identity_{index}_{depth}", {"op": "eval", "row": [], "expr": expr})
    for arity in (0, 2):
        add(f"identity_invalid_{arity}", {"op": "eval", "row": [], "expr": {
            "kind": "identity", "args": [literal(value("bool", True))] * arity}})

    rng = random.Random(820)
    for index in range(600):
        kind = ("i64", "u64", "decimal", "mixed")[index % 4]
        values = []
        for _ in range(rng.randrange(0, 10)):
            actual = rng.choice(("i64", "u64", "decimal")) if kind == "mixed" else kind
            if actual == "decimal":
                coefficient = rng.randrange(-maximum, maximum + 1)
                scale = rng.randrange(29)
                digits = str(abs(coefficient)).rjust(scale + 1, "0")
                encoded = ("-" if coefficient < 0 else "") + (digits[:-scale] + "." + digits[-scale:] if scale else digits)
                values.append(value(actual, encoded))
            else:
                values.append(value(actual, rng.choice(limits[actual]) if rng.randrange(2) else
                                    rng.randrange(-(1 << 63), (1 << 63)) if actual == "i64" else rng.randrange(1 << 64)))
        query(f"random_{index}_{kind}", values)
    return {"schema": "teaql.cpp.inmemory_corpus.v1", "runtime_commit": "ebbc6c3ef3f241e4f35f4db997944fe31853cc51", "cases": cases}


if __name__ == "__main__":
    path = Path(__file__).with_name("inmemory_corpus.json")
    document = corpus()
    names = [case["name"] for case in document["cases"]]
    if not names or len(set(names)) != len(names):
        raise RuntimeError("Every corpus case needs a unique name")
    path.write_text(json.dumps(document, indent=2, ensure_ascii=False) + "\n")
    print(f"Retained {len(names)} public row-engine inputs in {path.name}")
