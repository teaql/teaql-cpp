"""Qualify the selected statistical-order fixture without changing the runtime."""

import hashlib
from pathlib import Path

from historical_query_inputs import BASE, digest, require, strict_json
from inherited_graph_diagnostic_sources import validate_guard_source as validate_previous_guard


PREDECESSOR = BASE / "m7_statistical_fixture_source_predecessor.json"
PREDECESSOR_SHA256 = "d51b72001e71c695092bdd275585f7ff758e8fed21f0b00a5c37a39b56d620ed"
FIXTURE = "tests/parity/teaql_sql/executor_contracts.cpp"
GUARD = "tests/migration_8_2_0/historical_query_current_bindings.py"
IMPORT = "from statistical_fixture_sources import FIXTURE as STATISTICAL_FIXTURE, validate_source as validate_statistical_fixture, validate_guard as validate_statistical_guard\n"
BRANCH = '''        elif name == STATISTICAL_FIXTURE:
            validate_statistical_fixture(path.read_bytes(), checksum)
            data["acceptance_sha256"][name] = digest(path)
'''


def predecessor():
    require(digest(PREDECESSOR) == PREDECESSOR_SHA256, "Preserve the exact statistical fixture predecessor")
    value = strict_json(PREDECESSOR.read_text())
    require(value["schema"] == "teaql.cpp.m7.statistical_fixture_source_predecessor.v1"
            and value["full_native_ctest_terminal"] is True
            and value["production_changes"] is False
            and set(value["files"]) == {FIXTURE, GUARD}, "Complete fixture/guard transition required")
    for image in value["files"].values():
        require(hashlib.sha256(image["source"].encode()).hexdigest() == image["sha256"],
                "Statistical fixture predecessor source identity differs")
    validate_previous_guard(value["files"][GUARD]["source"].encode())
    return value


def replace_once(source, before, after):
    require(source.count(before) == 1, "Keep the exact statistical fixture transition boundary")
    return source.replace(before, after, 1)


def expected_fixture():
    source = predecessor()["files"][FIXTURE]["source"]
    source = replace_once(source,
        '        query.project_expr("marker", Expr::value(f.owner, number))\n',
        '        query.project_expr("marker", Expr::value(f.owner, number))\n'
        '            .project_expr("sort_key", Expr::value(f.owner, number + 3))\n')
    source = replace_once(source,
        '        for (auto value : {number, number + 3, number + 1}) {\n',
        '        for (auto value : {number, number + 3, number + 3, number + 1}) {\n')
    return source.encode()


def expected_guard():
    source = predecessor()["files"][GUARD]["source"]
    source = replace_once(source, "PINS = BASE /", IMPORT + "\nPINS = BASE /")
    source = replace_once(source,
        "    validate_guard_source(Path(__file__).read_bytes())\n",
        "    validate_statistical_guard(Path(__file__).read_bytes())\n")
    return replace_once(source,
        "        else:\n            require(digest(path) == checksum,",
        BRANCH + "        else:\n            require(digest(path) == checksum,").encode()


def validate_source(body, previous_checksum):
    require(previous_checksum == predecessor()["files"][FIXTURE]["sha256"]
            and type(body) is bytes and body == expected_fixture(),
            "Only the selected-order projection and its binding-order correction are admitted")


def validate_guard(body):
    require(type(body) is bytes and body == expected_guard(),
            "Keep every preceding acceptance identity and admit only the qualified statistical fixture")
