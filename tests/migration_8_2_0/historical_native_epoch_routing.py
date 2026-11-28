"""Preserve current registrations while admitting the remaining original native epoch."""

import argparse
import copy
import gzip
import hashlib
import json
from pathlib import Path
import subprocess

from historical_native_epoch import qualified_epoch, strict_json, require
from historical_mutation_values_registration import row_normalizer
from historical_query_complete_routing_preparation import inventory, properties


ROOT = Path(__file__).resolve().parents[2]
BASE = ROOT / "measurements/migration/2026_11_23_rust_8_2_0"
PROGRAM = Path(__file__).resolve()
PREDECESSOR = BASE / "m7_native_epoch_routing_predecessor.json"
PREDECESSOR_SHA256 = "2fe19b19ce98bf9cd6bb6fd183c7fafbaabbd9b6c0bc786e192714a4601db365"
CMAKE = "cmake/historical_query.cmake"
ISOLATION = "tests/migration_8_2_0/isolated_test_registration.py"
HELPER = "cmake/historical_native_epoch.cmake"
EPOCH = ROOT / "tests/migration_8_2_0/historical_native_epoch.py"
CURRENT = ROOT / "tests/migration_8_2_0/deferred_resource_current.py"
FIXTURE = "tests/parity/deferred_resource_replacement_probe.cpp"
FIXTURE_BEFORE = "ad1124b21967012be2bc63135cd1d0b3d8c6b5d1872d7eab12c40b6249583a86"
FIXTURE_AFTER = "ed4afacb60c76b91a7382cb8fb57736f5b645679b971c26107761738ab4072b9"
RESOURCE_TESTS = {"deferred_resource_replacement_contracts": "teaql_deferred_resource_replacement_probe",
                  "module_deferred_resource_replacement_contracts": "teaql_module_deferred_resource_replacement_probe"}
LABELS = {"historical_5_0_6", "historical_native64", "complete_native_epoch"}
REGISTRATION_PROGRAMS = {
    "logging": "tests/migration_8_2_0/current_logging_registration.py",
    "entity_runtime": "tests/migration_8_2_0/current_entity_runtime_registration.py",
}
REGISTRATION_TESTS = {"migration_8_2_0_historical_" + family + "_" + mode + "_registration"
                      for family in REGISTRATION_PROGRAMS for mode in ("ordinary", "optimized")}
ASSETS = {
    HELPER: "b10c1aac93788185d79ea28050ead7254e279322fd3208327d1757f752c28369",
    "tests/migration_8_2_0/deferred_resource_current.py": "428f70ed25511b6b9a842cbfaeb06481c49e96734b931271f59ba2a64642da0d",
    "tests/migration_8_2_0/check_deferred_resource_current.py": "1f78037d048d8ae3d323b1c4093c67a7e44e537783d8ad152c0eb13269f5602b",
    "tests/migration_8_2_0/historical_native_epoch.py": "01c86c3754f0f95c553ae8fc6a149d03f8195e55c84d59419d0bfeb096a7002b",
    "tests/migration_8_2_0/check_historical_native_epoch.py": "6341b162db8418a3548066fe2abdcda27d19c2f1c708aaf18de7cbb4790399ab",
    'tests/migration_8_2_0/current_logging_registration.py': 'bb48be3af36376e16e81a340c57a7b525afd2a17ee5d95d44b0a992250fba34e',
    'tests/migration_8_2_0/current_entity_runtime_registration.py': '8ea9b15346500ad99e39443569d20d9ec63757ee6444c48552c0d3baa3bb7f08',
    'cmake/historical_logging.cmake': '09ff3ed212556baaccf98fecd530ab6021824690bb56a4ce03c592e478f252a0',
    'cmake/historical_entity_runtime.cmake': 'c0f15967df891919422ffea1a0d5577dc12cde53272c9114ca4c272fd3ae7d41',
}


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def predecessor():
    require(digest(PREDECESSOR) == PREDECESSOR_SHA256, "Preserve the complete preceding routing frame")
    value = strict_json(PREDECESSOR.read_bytes())
    require(value["schema"] == "teaql.cpp.m7.native_epoch_routing_predecessor.v1"
            and value["complete"] is True and value["routing_active"] is False,
            "Invalid preceding routing frame")
    return value


def replace_once(source, before, after):
    require(source.count(before) == 1, "The exact preceding dispatch boundary changed")
    return source.replace(before, after, 1)


def expected_source(name):
    require(name in (CMAKE, ISOLATION), "Only the declared source owners may change")
    source = predecessor()["files"][name]["source"]
    if name == CMAKE:
        source = replace_once(source, "function(teaql_query_add_test)\n",
            "function(teaql_query_add_test)\n"
            "    if(ARGV0 STREQUAL \"NAME\")\n"
            "        teaql_native_epoch_add_test(teaql_epoch_handled \"${ARGV1}\")\n"
            "        if(teaql_epoch_handled)\n"
            "            return()\n"
            "        endif()\n"
            "    endif()\n")
        return (source + "\ninclude(${PROJECT_SOURCE_DIR}/cmake/historical_native_epoch.cmake)\n").encode()
    source = replace_once(source, "def validate_sources():\n",
        "def validate_sources():\n"
        "    from historical_native_epoch_routing import restore_cmake_source as restore_epoch_source\n")
    source = replace_once(source, "        require((ROOT / name).read_bytes() == expected_source(name),",
        "        require(restore_epoch_source(name, (ROOT / name).read_bytes()) == expected_source(name),")
    source = replace_once(source, "def restore_cmake_source(name, body):\n",
        "def restore_cmake_source(name, body):\n"
        "    from historical_native_epoch_routing import restore_cmake_source as restore_epoch_source\n"
        "    body = restore_epoch_source(name, body)\n")
    for function in ("validate_registration", "restore_registry"):
        anchor = "def " + function + "(document, build, profile):\n"
        source = replace_once(source, anchor, anchor
            + "    from historical_native_epoch_routing import restore_registry as restore_epoch_registry\n"
            + "    document = restore_epoch_registry(document, build, profile)\n")
    return source.encode()


def validate_assets():
    for name, checksum in ASSETS.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path) == checksum,
                "A qualified epoch/current observer input changed: " + name)


def validate_source_transition(name, body):
    from historical_imported_epoch_routing import restore_source
    body = restore_source(name, body)
    require(name in (CMAKE, ISOLATION) and type(body) is bytes
            and body == expected_source(name),
            "Only the exact declared source successor is qualified: " + str(name))


def validate_sources(prepared=False):
    validate_assets()
    for name in (CMAKE, ISOLATION):
        if prepared:
            require((ROOT / name).read_bytes() == predecessor()["files"][name]["source"].encode(),
                    "Preserve the exact source predecessor during preparation: " + name)
        else:
            validate_source_transition(name, (ROOT / name).read_bytes())
    require(digest(ROOT / FIXTURE) == (FIXTURE_BEFORE if prepared else FIXTURE_AFTER),
            "The current resource observer must retain its qualified complete fixture")


def restore_cmake_source(name, body):
    from historical_imported_epoch_routing import restore_source
    body = restore_source(name, body)
    if name != CMAKE:
        return body
    before = predecessor()["files"][CMAKE]["source"].encode()
    if body == before:
        return body
    validate_source_transition(CMAKE, body)
    validate_assets()
    return before


def parent_inventory(build, profile):
    require(profile in ("native", "modules_native"), "Select a qualified native configuration")
    value = predecessor()["profiles"][profile]
    path = ROOT / value["path"]
    require(digest(path) == value["sha256"], "The complete preceding actual registry changed")
    document = strict_json(gzip.decompress(path.read_bytes()))
    require(len(inventory(document)) == value["test_count"], "Incomplete preceding actual registry")
    old_build = value["build_directory"]
    old_root = str(Path(old_build).parent)
    new_build = str(Path(build).resolve())

    def relocate(item):
        if type(item) is str:
            return item.replace(old_build, new_build).replace(old_root, str(ROOT))
        if type(item) is list:
            return [relocate(child) for child in item]
        if type(item) is dict:
            return {key: relocate(child) for key, child in item.items()}
        return item

    return relocate(document)


def new_names():
    return {"migration_8_2_0_native_epoch_" + mode + "_" + kind
            for mode in ("ordinary", "optimized") for kind in ("registration", "controls")}


def expected_inventory(build, profile):
    result = parent_inventory(build, profile)
    before = inventory(result)
    python = before["historical_5_0_6_query_checkpoint"]["command"][0]
    historical = set(qualified_epoch())
    require(historical <= set(before), "Every qualified historical responsibility must remain registered")
    for name in historical:
        row = before[name]
        row["command"] = [python, "-B", str(EPOCH), "--check-test", name]
        props = properties(row)
        props["LABELS"] = sorted(set(props.get("LABELS", [])) | LABELS)
        row["properties"] = [{"name": key, "value": value} for key, value in sorted(props.items())]
    for name in set(RESOURCE_TESTS) & set(before):
        binary = str(Path(build).resolve() / ("modules/" if name.startswith("module_") else "")
                     / RESOURCE_TESTS[name])
        before[name]["command"] = [python, "-B", str(ROOT / "scripts/run_isolated_test.py"),
                                  "--", python, "-B", str(CURRENT), "--cpp", binary]
    for family, program in REGISTRATION_PROGRAMS.items():
        previous = str(ROOT / ("tests/migration_8_2_0/historical_" + family + "_registration.py"))
        for mode in ("ordinary", "optimized"):
            command = before["migration_8_2_0_historical_" + family + "_" + mode + "_registration"]["command"]
            require(command.count(previous) == 1, "Preserve the exact original registration command")
            command[command.index(previous)] = str(ROOT / program)
    for mode in ("ordinary", "optimized"):
        for kind in ("registration", "controls"):
            command = [python, "-B"] + (["-O"] if mode == "optimized" else [])
            command += [str(PROGRAM), "--profile", profile, "--build",
                        str(Path(build).resolve()), "--" + kind]
            result["tests"].append({
                "name": "migration_8_2_0_native_epoch_" + mode + "_" + kind,
                "command": command,
                "properties": [
                    {"name": "LABELS", "value": ["historical_routing", "migration_8_2_0", "native_epoch"]},
                    {"name": "TIMEOUT", "value": 180.0},
                    {"name": "WORKING_DIRECTORY", "value": str(Path(build).resolve())},
                ],
            })
    return result


def validate_registration(document, build, profile):
    from historical_imported_epoch_routing import restore_registry as restore_imported_registry
    document = restore_imported_registry(document, build, profile)
    actual = inventory(document)
    expected = inventory(expected_inventory(build, profile))
    require(set(expected) <= set(actual), "Preserve every preceding check and all four new controls")
    extra = set(actual) - set(expected)
    if extra:
        from isolated_test_registration import validate_independent_rows
        validate_independent_rows(extra, actual, expected)
        require(all(str(PROGRAM) not in actual[name].get("command", []) for name in extra),
                "An independent extension cannot alias this epoch's registered controls")
    python = expected["historical_5_0_6_query_checkpoint"]["command"][0]
    normalize = row_normalizer(build, python)
    for name in expected:
        require(json.dumps(normalize(actual[name]), sort_keys=True, allow_nan=False)
                == json.dumps(normalize(expected[name]), sort_keys=True, allow_nan=False),
                "A current command, historical route or fixture obligation changed: " + name)
    return {"complete": True, "profile": profile, "registered_tests": len(actual),
            "historical_native_routes": 289,
            "current_resource_routes": len(set(RESOURCE_TESTS) & set(expected)),
            "all_fixture_obligations_preserved": True, "whole_goal_complete": False}


def restore_registry(document, build, profile):
    from historical_imported_epoch_routing import restore_registry as restore_imported_registry
    document = restore_imported_registry(document, build, profile)
    actual = inventory(document)
    markers = {str(PROGRAM), str(EPOCH), str(CURRENT)}
    if not (set(actual) & new_names()
            or any(markers.intersection(row.get("command", [])) for row in actual.values())):
        return document
    validate_registration(document, build, profile)
    before = inventory(parent_inventory(build, profile))
    changed = set(qualified_epoch()) | (set(RESOURCE_TESTS) & set(before)) | REGISTRATION_TESTS
    result = copy.deepcopy(document)
    result["tests"] = [row for row in result["tests"] if row["name"] not in new_names()]
    for row in result["tests"]:
        if row["name"] in changed:
            row["command"] = copy.deepcopy(before[row["name"]]["command"])
            row["properties"] = copy.deepcopy(before[row["name"]]["properties"])
    return result


def controls(build, profile):
    expected = expected_inventory(build, profile)
    report = validate_registration(expected, build, profile)
    restored = restore_registry(expected, build, profile)
    before = parent_inventory(build, profile)
    python = inventory(before)["historical_5_0_6_query_checkpoint"]["command"][0]
    normalize = row_normalizer(build, python)
    require({name: normalize(row) for name, row in inventory(restored).items()}
            == {name: normalize(row) for name, row in inventory(before).items()},
            "The preceding logical registration view changed")
    refused = []

    def reject(label, action):
        try:
            action()
        except (ValueError, RuntimeError, KeyError, TypeError):
            refused.append(label)
        else:
            raise ValueError("Accepted corrupt epoch registration: " + label)

    historical = sorted(qualified_epoch())[0]
    for mutation in ("missing_route", "wrong_original", "wrong_program", "lost_fixture",
                     "current_command", "missing_launcher", "missing_test", "duplicate_test",
                     "missing_control", "control_command", "unrelated_command", "numeric_boolean"):
        changed = copy.deepcopy(expected)
        table = inventory(changed)
        row = table[historical]
        if mutation == "missing_route":
            row["command"] = inventory(before)[historical]["command"]
        elif mutation == "wrong_original":
            row["command"][-1] = "deferred_resource_replacement_contracts"
        elif mutation == "wrong_program":
            row["command"][2] = str(CURRENT)
        elif mutation == "lost_fixture":
            row["properties"] = []
        elif mutation == "current_command":
            table["deferred_resource_replacement_contracts"]["command"][-1] = "/unqualified/observer"
        elif mutation == "missing_launcher":
            table["deferred_resource_replacement_contracts"]["command"] = table["deferred_resource_replacement_contracts"]["command"][4:]
        elif mutation == "missing_test":
            changed["tests"].pop(0)
        elif mutation == "duplicate_test":
            changed["tests"].append(copy.deepcopy(row))
        elif mutation == "missing_control":
            changed["tests"] = [item for item in changed["tests"] if item["name"] != sorted(new_names())[0]]
        elif mutation == "control_command":
            table[sorted(new_names())[0]]["command"].append("--unqualified")
        elif mutation == "unrelated_command":
            table["core_model_contracts"]["command"].append("--unqualified")
        else:
            chosen = next(value for value in table.values()
                          if any(type(prop["value"]) is bool for prop in value["properties"]))
            prop = next(prop for prop in chosen["properties"] if type(prop["value"]) is bool)
            prop["value"] = int(prop["value"])
        reject(mutation, lambda changed=changed: validate_registration(changed, build, profile))
    for name in (CMAKE, ISOLATION):
        body = expected_source(name)
        validate_source_transition(name, body)
        require(type(body) is bytes and body != predecessor()["files"][name]["source"].encode(),
                "Both explicit source transitions are required")
        reject("changed_source_" + name,
               lambda name=name, body=body: validate_source_transition(name, body + b"\n# changed\n"))
        reject("stale_source_" + name, lambda name=name: validate_source_transition(
            name, predecessor()["files"][name]["source"].encode()))
        if name == CMAKE:
            require(restore_cmake_source(name, body)
                    == predecessor()["files"][name]["source"].encode(), "CMake restoration changed")
            reject("unqualified_cmake_source", lambda: restore_cmake_source(name, body + b"\n# changed\n"))
    report.update(rejected_corruptions=refused, source_transitions_prepared=2,
                  synthetic_registration_controls=True)
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--profile", choices=("native", "modules_native"), required=True)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--prepared", action="store_true")
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--registration", action="store_true")
    action.add_argument("--controls", action="store_true")
    args = parser.parse_args()
    validate_sources(prepared=args.prepared)
    if args.controls:
        result = controls(args.build, args.profile)
    else:
        require(not args.prepared, "Preparation cannot claim actual new CTest registration")
        document = strict_json(subprocess.check_output(
            ["ctest", "--test-dir", str(args.build), "--show-only=json-v1"], text=True))
        result = validate_registration(document, args.build, args.profile)
    result["preparation_only"] = args.prepared
    print(json.dumps(result))
