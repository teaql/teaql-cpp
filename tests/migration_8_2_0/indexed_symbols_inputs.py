#!/usr/bin/env python3
"""Exact-source immutable dictionary inputs and observer fixture production."""
import hashlib
import json
from pathlib import Path

from stream_capture_decision_contract import ContractError, same, strict_json

ROOT = Path(__file__).resolve().parents[2]
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
REFERENCE = ROOT / ".reference/teaql_rs_8_2_0"
CORPUS = ROOT / "tests/parity/indexed_symbols_corpus_8_2_0.json"
SOURCES = ["teaql-core/src/symbol.rs", "teaql-core/src/mutation.rs", "teaql-core/src/entity.rs",
           "teaql-core/src/meta.rs", "teaql-runtime/src/entity_runtime.rs"]
SLOTS = [0, 1, 2, 3, 7, 15, 31, 255, 256, 4294967295]
QUERIES = ["", "#extra", "_type_", "a", "id", "name", "unknown", "é", "雪", "embedded\x00name"]
INTEGERS = [0, 1, 17, 2147483648, 4294967295]


def require(condition, message):
    if not condition:
        raise ContractError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def canonical_cases():
    cases = []

    def add(name, fields=(), relations=(), entities=("School",), entity=0):
        queries = list(dict.fromkeys([*QUERIES, *fields, *relations]))
        cases.append({"case": name, "entities": list(entities), "entity": entity,
                      "fields": list(fields), "relations": list(relations), "queries": queries})

    add("empty_model", entities=())
    add("outside_model", ["#invalid"], ["b", "a"], entity=1)
    add("outside_maximum_id", entity=4294967295)
    add("empty_layout")
    add("ordinary", ["id", "name", "version"], ["children", "parent"])
    add("second_unsorted_model_entity", ["id"], entities=("Zebra", "Alpha"), entity=1)
    add("empty_entity_name", ["id"], entities=("",))
    add("duplicate_model_names", ["id"], entities=("School", "School"), entity=1)
    add("unicode", ["ID", "a", "é", "雪"], ["父", "生徒"], entities=("School", "学校"), entity=1)
    add("embedded_model_name", ["id"], entities=("Model\x00Variant",))
    add("empty_field", [""])
    add("dynamic_field_prefix", ["#dynamic", "id"])
    add("private_field_prefix", ["_private", "id"])
    add("reversed_fields", ["b", "a"])
    add("duplicate_fields", ["id", "id"])
    add("invalid_field_before_order", ["z", "", "a"], ["b", "a"])
    add("invalid_field_prefix_before_order", ["z", "_private", "a"], ["b", "a"])
    add("field_order_before_relation_order", ["b", "a"], ["b", "a"])
    add("reversed_relations", ["id"], ["b", "a"])
    add("duplicate_relations", ["id"], ["children", "children"])
    add("reserved_relation_names", ["id"], ["", "#dynamic", "_view", "pupils"])
    add("control_names", ["\x00", "\t", "\n", "\r", "embedded\x00name"], ["\x00", "\n"])
    add("punctuation_names", ['a"quoted', "b\\slash", "c-d", "d.e", "e_f"], ["a:b", "c/d"])
    add("case_sensitive", ["ID", "Id", "id"], ["Parent", "parent"])
    add("field_relation_same_name", ["id", "name"], ["id", "name"])
    add("long_names", ["a" * 96, "z" * 192], ["relation_" + "r" * 96])
    add("sixteen_fields", [f"field_{i:03}" for i in range(16)], ["related"])
    add("two_hundred_fifty_six_fields", [f"field_{i:03}" for i in range(256)], ["related"])
    add("unicode_duplicate", ["雪", "雪"], ["父", "父"])
    add("unicode_reverse", ["雪", "é"], ["生徒", "父"])
    add("one_field", ["id"])
    add("one_relation", (), ["parent"])
    return cases


def canonical_corpus():
    return {"schema": "teaql.cpp.indexed_symbols_corpus.v1", "runtime_commit": COMMIT,
            "source_sha256": {name: digest(REFERENCE / name) for name in SOURCES},
            "slots": SLOTS, "integers": INTEGERS, "cases": canonical_cases(),
            "scope": "Immutable dictionary identities, exact validation/lookup and complete structural Debug; not indexed MutationValues, ledger binding, descriptor sharing or generated delivery"}


def validate_corpus(value):
    require(same(value, canonical_corpus()), "The complete exact-source symbol corpus is required")
    return value


def literal(text, language):
    parts = []
    for ch in text:
        if ch == '"':
            parts.append('\\"')
        elif ch == "\\":
            parts.append("\\\\")
        elif ord(ch) < 32 or ord(ch) == 127:
            parts.append("\\u{" + format(ord(ch), "x") + "}" if language == "rust" else "\\" + format(ord(ch), "03o"))
        else:
            parts.append(ch)
    return '"' + "".join(parts) + '"'


def cpp_fixture(corpus):
    validate_corpus(corpus)
    text = ["// Generated test inputs from the strict shared symbol corpus.", "namespace symbol_cases {",
            "using namespace teaql;", "template <std::size_t I> struct Generation;",
            "template <std::size_t I> struct ForeignGeneration;", "template <std::size_t I> struct Definition;",
            "template <std::size_t I> struct DuplicateDefinition;", "template <std::size_t I> struct ForeignDefinition;",
            "template <std::size_t N> constexpr std::string_view view(const char (&value)[N]) { return {value, N - 1}; }",
            "struct Case { std::string_view label; const EntitySymbols* symbols; const EntitySymbols* duplicate;",
            "const EntitySymbols* foreign; const EntitySymbols* repeated; std::span<const std::string_view> queries; };",
            "inline constexpr std::uint32_t slots[] = {" + ", ".join(str(n) + "u" for n in SLOTS) + "};",
            "inline constexpr std::uint32_t integers[] = {" + ", ".join(str(n) + "u" for n in INTEGERS) + "};"]
    for i, row in enumerate(corpus["cases"]):
        entities = "".join(", " + literal(name, "cpp") for name in row["entities"])
        fields = "SymbolNames<" + ", ".join(literal(name, "cpp") for name in row["fields"]) + ">"
        relations = "SymbolNames<" + ", ".join(literal(name, "cpp") for name in row["relations"]) + ">"
        text += [f"inline constexpr auto& model_{i} = ModelSymbols::literal<Generation<{i}>{entities}>();",
                 f"inline constexpr auto& foreign_model_{i} = ModelSymbols::literal<ForeignGeneration<{i}>{entities}>();"]
        for prefix, definition, model in [("value", "Definition", "model"), ("duplicate", "DuplicateDefinition", "model"),
                                           ("foreign", "ForeignDefinition", "foreign_model")]:
            text.append(f"inline constexpr auto& {prefix}_{i} = EntitySymbols::literal<{definition}<{i}>, {model}_{i}, EntityTypeId{{{row['entity']}u}}, {fields}, {relations}>();")
        text += [f"inline constexpr std::string_view queries_{i}[] = {{"
                 + ", ".join("view(" + literal(name, "cpp") + ")" for name in row["queries"]) + "};"]
    text.append("inline constexpr Case cases[] = {")
    for i, row in enumerate(corpus["cases"]):
        entities = "".join(", " + literal(name, "cpp") for name in row["entities"])
        fields = "SymbolNames<" + ", ".join(literal(name, "cpp") for name in row["fields"]) + ">"
        relations = "SymbolNames<" + ", ".join(literal(name, "cpp") for name in row["relations"]) + ">"
        repeated = f"&EntitySymbols::literal<Definition<{i}>, model_{i}, EntityTypeId{{{row['entity']}u}}, {fields}, {relations}>()"
        text.append("{" + f"{literal(row['case'], 'cpp')}, &value_{i}, &duplicate_{i}, &foreign_{i}, {repeated}, queries_{i}" + "},")
    return "\n".join([*text, "};", "}", ""])


def rust_fixture(corpus):
    validate_corpus(corpus)
    text = ["// Generated test inputs from the strict shared symbol corpus.",
            "struct Case { label: &'static str, symbols: &'static EntitySymbols, duplicate: &'static EntitySymbols,",
            "foreign: &'static EntitySymbols, repeated: &'static EntitySymbols, queries: &'static [&'static str] }",
            "static SLOTS: &[u32] = &[" + ", ".join(str(n) for n in SLOTS) + "];",
            "static INTEGERS: &[u32] = &[" + ", ".join(str(n) for n in INTEGERS) + "];"]
    for i, row in enumerate(corpus["cases"]):
        names = lambda values: "&[" + ", ".join(literal(name, "rust") for name in values) + "]"
        text += [f"static MODEL_{i}: ModelSymbols = ModelSymbols {{ entities: {names(row['entities'])} }};",
                 f"static FOREIGN_MODEL_{i}: ModelSymbols = ModelSymbols {{ entities: {names(row['entities'])} }};"]
        for prefix, model in [("VALUE", "MODEL"), ("DUPLICATE", "MODEL"), ("FOREIGN", "FOREIGN_MODEL")]:
            text.append(f"static {prefix}_{i}: EntitySymbols = EntitySymbols {{ model: &{model}_{i}, entity: EntityTypeId({row['entity']}), fields: {names(row['fields'])}, relations: {names(row['relations'])} }};")
    text.append("static CASES: &[Case] = &[")
    for i, row in enumerate(corpus["cases"]):
        text.append(f"Case {{ label: {literal(row['case'], 'rust')}, symbols: &VALUE_{i}, duplicate: &DUPLICATE_{i}, foreign: &FOREIGN_{i}, repeated: &VALUE_{i}, queries: "
                    + "&[" + ", ".join(literal(name, "rust") for name in row["queries"]) + "] },")
    return "\n".join([*text, "];", ""])

