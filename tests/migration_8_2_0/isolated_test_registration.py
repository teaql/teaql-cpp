"""Qualify native test launchers before presenting preceding registry views."""

import argparse
import copy
import gzip
import hashlib
from pathlib import Path
import subprocess
import sys

from historical_query_inputs import ROOT, BASE, digest, require, strict_json
from historical_mutation_values_registration import row_normalizer


PREDECESSOR = BASE / "m7_isolated_native_launcher_predecessor.json"
PREDECESSOR_SHA256 = "9c1665a9ac693c155cc12e3b7d871c33f721e9958c1e1a2750ce09ca88cc64e0"
CMAKE = "cmake/historical_query.cmake"
JOIN = "tests/migration_8_2_0/current_comparison_bindings.py"
PROGRAM = ROOT / "tests/migration_8_2_0/isolated_test_registration.py"
RUNNER = ROOT / "scripts/run_isolated_test.py"
GENERATED_COMMANDS = BASE / "m7_isolated_native_launcher_generated_commands.json.gz"
GENERATED_COMMANDS_SHA256 = "b78dd506d6a831933d4a0489350a0a143c06978e67d608438dbddaaf1c80fcc2"
OBSERVER_PREDECESSOR = BASE / "m7_observer_parent_predecessor.json"
OBSERVER_PREDECESSOR_SHA256 = "d80a6277c8f6f794296240c39bc2917f64b536cdd092573fba7732c54e289438"
OBSERVER_CMAKE = "tests/migration_8_2_0/CMakeLists.txt"
OBSERVER_GUARD = "tests/migration_8_2_0/historical_query_current_bindings.py"
ASSETS = {
    "scripts/run_isolated_test.py": "49db1f0ee017d27714083ba036f2da956ad06c86a6c78a638d3ddd30c5039449",
    "cmake/isolated_tests.cmake": "c5650f97d833bc4e2e93f18bc46960ea38f4c883becc639630aa2f554d751ef9",
    "tests/migration_8_2_0/check_isolated_test_runner.py": "139fc99ec08f249ef60536a90341536a51b1db718691c1023b530aa08a9ed7e2",
    "tests/migration_8_2_0/check_isolated_test_cmake.py": "c1a68aed5d2d0de248d11aa7d59500dffb2e1359b9ca94f48db9eae6535d6fc8",
}


def predecessor():
    require(digest(PREDECESSOR) == PREDECESSOR_SHA256, "Preserve the complete pre-launcher source and registries")
    value = strict_json(PREDECESSOR.read_text())
    require(value["schema"] == "teaql.cpp.m7.isolated_native_launcher_predecessor.v1"
            and value["production_changes"] is False, "Native isolation cannot change production semantics")
    for image in value["files"].values():
        require(hashlib.sha256(image["source"].encode()).hexdigest() == image["sha256"],
                "Preserve each original isolation source body")
    return value


def observer_predecessor():
    require(digest(OBSERVER_PREDECESSOR) == OBSERVER_PREDECESSOR_SHA256,
            "Preserve the complete observer-parent source transition")
    value = strict_json(OBSERVER_PREDECESSOR.read_text())
    require(value["previous_ctest_terminal"] is True and value["production_changes"] is False,
            "Observer isolation follows the terminal failed invocation")
    for image in value["files"].values():
        require(hashlib.sha256(image["source"].encode()).hexdigest() == image["sha256"],
                "Keep the exact observer-parent source preimages")
    return value


def replace_once(source, before, after):
    require(source.count(before) == 1, "Keep the exact observer-parent declaration boundary")
    return source.replace(before, after, 1)


def expected_observer_cmake():
    source = observer_predecessor()["files"][OBSERVER_CMAKE]["source"]
    for family, flags in (("runtime_helper", "teaql_helper_differential_python_flags"),
                          ("statistical_membership", "teaql_helper_differential_python_flags"),
                          ("query_request", "teaql_query_request_python_flags"),
                          ("request_tree", "teaql_request_tree_python_flags")):
        action = "governance" if family == "statistical_membership" else "differential"
        before = ("        add_test(NAME migration_8_2_0_" + family + "_${mode}_" + action + "\n"
                  "            COMMAND ${Python3_EXECUTABLE} ${" + flags + "}")
        source = replace_once(source, before, before.replace("COMMAND ${Python3_EXECUTABLE}",
                                                            "COMMAND teaql_isolated_probe_python"))
    for family in ("inherited_graph", "statistical_execution"):
        prefix = "teaql_" + family
        before = "                set(" + prefix + "_script inherited_graph_contract.py)" if family == "inherited_graph" else "                set(" + prefix + "_gate compare_statistical_execution.py)"
        source = replace_once(source, before,
                              "                set(" + prefix + "_python teaql_isolated_probe_python)\n" + before)
        before = "                set(" + prefix + "_script inherited_graph_controls.py)" if family == "inherited_graph" else "                set(" + prefix + "_gate statistical_execution_controls.py)"
        source = replace_once(source, before,
                              "                set(" + prefix + "_python ${Python3_EXECUTABLE})\n" + before)
        source = replace_once(source, "COMMAND ${Python3_EXECUTABLE} ${" + prefix + "_python_flags}",
                              "COMMAND ${" + prefix + "_python} ${" + prefix + "_python_flags}")
    before = "            add_test(NAME migration_8_2_0_model_json_retained_${mode}_${gate}\n"
    addition = ("            set(teaql_model_json_python ${Python3_EXECUTABLE})\n"
                "            if(gate STREQUAL \"compare\")\n"
                "                set(teaql_model_json_python teaql_isolated_probe_python)\n"
                "            endif()\n")
    source = replace_once(source, before, addition + before)
    source = replace_once(source, before + "                COMMAND ${Python3_EXECUTABLE} -B ${flags}",
                          before + "                COMMAND ${teaql_model_json_python} -B ${flags}")
    return source.encode()


def validate_observer_source(body, previous_checksum):
    require(previous_checksum == observer_predecessor()["files"][OBSERVER_CMAKE]["sha256"]
            and type(body) is bytes and body == expected_observer_cmake(),
            "Only the fourteen declared observer-parent invocations may change")


def expected_observer_guard():
    from statistical_fixture_sources import validate_guard
    source = observer_predecessor()["files"][OBSERVER_GUARD]["source"]
    validate_guard(source.encode())
    source = replace_once(source, "PINS = BASE /",
        "from isolated_test_registration import OBSERVER_CMAKE, validate_observer_source, validate_observer_guard\n\nPINS = BASE /")
    source = replace_once(source, "    validate_statistical_guard(Path(__file__).read_bytes())\n",
                          "    validate_observer_guard(Path(__file__).read_bytes())\n")
    return replace_once(source, "        else:\n            require(digest(path) == checksum,",
        "        elif name == OBSERVER_CMAKE:\n"
        "            validate_observer_source(path.read_bytes(), checksum)\n"
        "            data[\"acceptance_sha256\"][name] = digest(path)\n"
        "        else:\n            require(digest(path) == checksum,").encode()


def validate_observer_guard(body):
    require(type(body) is bytes and body == expected_observer_guard(),
            "Preserve all preceding source obligations and the exact observer-parent admission")


def expected_source(name):
    require(name in (CMAKE, JOIN), "Only the declared launcher source owners may change")
    source = predecessor()["files"][name]["source"]
    if name == CMAKE:
        return (source + "\ninclude(${PROJECT_SOURCE_DIR}/cmake/isolated_tests.cmake)\n").encode()
    for anchor, insertion in (
        ("def restore_routing_source(name, body):\n",
         "    from isolated_test_registration import restore_cmake_source\n"
         "    body = restore_cmake_source(name, body)\n"),
        ("def restore_join_inventory(document, build, profile):\n",
         "    from isolated_test_registration import restore_registry\n"
         "    document = restore_registry(document, build, profile)\n"),
    ):
        require(source.count(anchor) == 1, "Keep the exact existing source/registry join boundaries")
        source = source.replace(anchor, anchor + insertion, 1)
    return source.encode()


def validate_assets():
    for name, checksum in ASSETS.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path) == checksum,
                "The qualified isolation runner or controls changed: " + name)


def validate_sources():
    from historical_native_epoch_routing import restore_cmake_source as restore_epoch_source
    validate_assets()
    for name in (CMAKE, JOIN):
        require(restore_epoch_source(name, (ROOT / name).read_bytes()) == expected_source(name),
                "Only the exact native-launcher source transition is qualified: " + name)
    validate_observer_source((ROOT / OBSERVER_CMAKE).read_bytes(),
                             observer_predecessor()["files"][OBSERVER_CMAKE]["sha256"])
    validate_observer_guard((ROOT / OBSERVER_GUARD).read_bytes())


def restore_cmake_source(name, body):
    from historical_native_epoch_routing import restore_cmake_source as restore_epoch_source
    body = restore_epoch_source(name, body)
    if name == CMAKE and body == expected_source(CMAKE):
        validate_assets()
        return predecessor()["files"][CMAKE]["source"].encode()
    return body


def rows(document):
    require(type(document) is dict and type(document.get("tests")) is list,
            "A complete CTest registry is required")
    result = {}
    for row in document["tests"]:
        require(type(row) is dict and type(row.get("name")) is str and row["name"] not in result,
                "Every test registration must have a unique name")
        result[row["name"]] = row
    return result


def parent_inventory(profile):
    require(profile in ("native", "modules_native"), "Select an explicit locked native frontend")
    image = predecessor()["inventories"][profile]
    path = ROOT / image["path"]
    require(digest(path) == image["sha256"], "Preserve the complete pre-launcher registry")
    result = strict_json(gzip.decompress(path.read_bytes()).decode())
    require(len(rows(result)) == image["test_count"], "The pre-launcher registry is incomplete")
    # CTest omits the command in its JSON when a target is not built yet. Keep
    # those raw observations and recover configured arguments from the original
    # generated test files, interpreted by CMake before any launcher was enabled.
    require(digest(GENERATED_COMMANDS) == GENERATED_COMMANDS_SHA256,
            "Preserve the complete original generated test commands")
    commands = strict_json(gzip.decompress(GENERATED_COMMANDS.read_bytes()).decode())["profiles"][profile]["commands"]
    require(set(commands) == set(rows(result)), "Every original configured command is required")
    for row in result["tests"]:
        require("command" not in row or row["command"] == commands[row["name"]],
                "Configured arguments differ from the original CTest observation")
        row["command"] = commands[row["name"]]
    return result


def selected_names(profile):
    before = rows(parent_inventory(profile))
    build = Path(predecessor()["inventories"][profile]["build_directory"])
    return {name for name, row in before.items()
            if row.get("command") and Path(row["command"][0]).is_relative_to(build)}


def observer_names():
    families = (("inherited_graph", "differential"), ("runtime_helper", "differential"),
                ("statistical_membership", "governance"), ("query_request", "differential"),
                ("request_tree", "differential"), ("statistical_execution", "differential"),
                ("model_json_retained", "compare"))
    return {"migration_8_2_0_" + family + "_" + mode + "_" + action
            for family, action in families for mode in ("ordinary", "optimized")}


def isolated_names(profile):
    return selected_names(profile) | observer_names()


def new_names():
    return {"migration_8_2_0_isolated_tests_" + mode + "_" + kind
            for mode in ("ordinary", "optimized") for kind in ("registration", "controls")}


def expected_inventory(build, profile):
    result = copy.deepcopy(parent_inventory(profile))
    before = rows(result)
    old_build = predecessor()["inventories"][profile]["build_directory"]
    old_root = str(Path(old_build).parent)
    build = str(Path(build).resolve())

    def relocate(value):
        if type(value) is str:
            return value.replace(old_build, build).replace(old_root, str(ROOT))
        if type(value) is list:
            return [relocate(item) for item in value]
        if type(value) is dict:
            return {key: relocate(item) for key, item in value.items()}
        return value

    result = relocate(result)
    before = rows(result)
    python = before["historical_5_0_6_query_checkpoint"]["command"][0]
    for name in isolated_names(profile):
        before[name]["command"] = [python, "-B", str(RUNNER), "--"] + before[name]["command"]
    for mode in ("ordinary", "optimized"):
        for kind in ("registration", "controls"):
            command = [python, "-B"] + (["-O"] if mode == "optimized" else [])
            command += [str(PROGRAM), "--profile", profile, "--build", build, "--" + kind]
            result["tests"].append({
                "name": "migration_8_2_0_isolated_tests_" + mode + "_" + kind,
                "command": command,
                "properties": [
                    {"name": "LABELS", "value": ["migration_8_2_0", "test_isolation"]},
                    {"name": "TIMEOUT", "value": 180.0},
                    {"name": "WORKING_DIRECTORY", "value": build},
                ],
            })
    return result


def validate_registration(document, build, profile):
    from historical_native_epoch_routing import restore_registry as restore_epoch_registry
    document = restore_epoch_registry(document, build, profile)
    actual = rows(document)
    expected = rows(expected_inventory(build, profile))
    require(set(actual) == set(expected), "Keep every existing test and exactly four isolation controls")
    python = expected["historical_5_0_6_query_checkpoint"]["command"][0]
    normalize = row_normalizer(build, python)
    for name in expected:
        require(normalize(actual[name]) == normalize(expected[name]),
                "A launcher, argument, fixture or unrelated registration changed: " + name)
    return {"complete": True, "profile": profile, "registered_tests": len(actual),
            "isolated_binary_tests": len(selected_names(profile)),
            "isolated_observer_parents": len(observer_names()),
            "preceding_registrations_preserved": True, "production_changed": False}


def validate_independent_rows(extra, actual, expected):
    historical_programs = set()
    for row in expected.values():
        props = {item["name"]: item["value"] for item in row.get("properties", [])}
        if "historical_5_0_6" in props.get("LABELS", []):
            historical_programs.update(value for value in row.get("command", []) if value.endswith(".py"))
    forbidden = historical_programs | {str(ROOT / JOIN)}
    for name in extra:
        row = actual[name]
        props = {item["name"]: item["value"] for item in row.get("properties", [])}
        require(name.startswith("migration_8_2_0_")
                and "migration_8_2_0" in props.get("LABELS", [])
                and "historical_5_0_6" not in props.get("LABELS", [])
                and not any(props.get(key) for key in
                            ("FIXTURES_SETUP", "FIXTURES_REQUIRED", "FIXTURES_CLEANUP", "DEPENDS"))
                and not props.get("DISABLED") and "SKIP_RETURN_CODE" not in props
                and not forbidden.intersection(row.get("command", [])),
                "Only independent current rows may extend a preceding logical registry: " + name)


def restore_registry(document, build, profile):
    from historical_native_epoch_routing import restore_registry as restore_epoch_registry
    document = restore_epoch_registry(document, build, profile)
    # Older controls may deliberately inspect their original, unwrapped registry.
    # Actual wrapped registries must pass the complete successor contract first.
    if not any(str(RUNNER) in row.get("command", []) for row in rows(document).values()):
        return document
    actual = rows(document)
    expected = rows(expected_inventory(build, profile))
    extra = set(actual) - set(expected)
    validate_independent_rows(extra, actual, expected)
    checked = copy.deepcopy(document)
    checked["tests"] = [row for row in checked["tests"] if row["name"] not in extra]
    validate_registration(checked, build, profile)
    result = copy.deepcopy(document)
    result["tests"] = [row for row in result["tests"] if row["name"] not in new_names()]
    selected = isolated_names(profile)
    for row in result["tests"]:
        if row["name"] in selected:
            row["command"] = row["command"][4:]
    return result


def controls(build, profile):
    expected = expected_inventory(build, profile)
    report = validate_registration(expected, build, profile)
    restored = restore_registry(expected, build, profile)
    require(set(rows(restored)) == set(rows(parent_inventory(profile))), "Preserve the complete parent view")
    selected = sorted(selected_names(profile))
    require(selected, "Real native binary launchers are required")
    corruptions = []
    for change in ("missing_launcher", "changed_argument", "wrong_runner", "observer_launcher", "observer_argument", "missing_test", "duplicate_test",
                   "fixture", "disabled", "control_command", "extra_test"):
        bad = copy.deepcopy(expected)
        table = rows(bad)
        row = table[selected[0]]
        if change in ("observer_launcher", "observer_argument"):
            row = table[sorted(observer_names())[0]]
            if change == "observer_launcher":
                row["command"] = row["command"][4:]
            else:
                row["command"].append("unapproved")
        elif change == "missing_launcher":
            row["command"] = row["command"][4:]
        elif change == "changed_argument":
            row["command"].append("unapproved")
        elif change == "wrong_runner":
            row["command"][2] = str(ROOT / "scripts/unqualified.py")
        elif change == "missing_test":
            bad["tests"].pop()
        elif change == "duplicate_test":
            bad["tests"].append(copy.deepcopy(row))
        elif change in ("fixture", "disabled"):
            row.setdefault("properties", []).append({"name": "DISABLED" if change == "disabled" else "FIXTURES_REQUIRED",
                                                      "value": True if change == "disabled" else ["unapproved"]})
        elif change == "control_command":
            table[sorted(new_names())[0]]["command"].append("--skip")
        else:
            bad["tests"].append({"name": "unapproved", "command": ["/bin/true"]})
        try:
            validate_registration(bad, build, profile)
        except (RuntimeError, ValueError):
            corruptions.append(change)
        else:
            raise RuntimeError("Registration corruption was admitted: " + change)
    report["corruptions_rejected"] = corruptions
    positive = copy.deepcopy(expected)
    peer = {"name": "migration_8_2_0_independent_current_positive",
            "command": [sys.executable, "-c", "pass"],
            "properties": [{"name": "LABELS", "value": ["migration_8_2_0", "core"]}]}
    positive["tests"].append(peer)
    bridged = restore_registry(positive, build, profile)
    require(peer["name"] in rows(bridged), "Preserve the preceding independent-current extension contract")
    refused = []
    for change in ("name", "label", "historical_label", "fixture_owner", "fixture_consumer",
                   "fixture_cleanup", "dependency", "disabled", "skip", "historical_caller",
                   "join_caller"):
        bad = copy.deepcopy(positive)
        row = rows(bad)[peer["name"]]
        props = {item["name"]: item["value"] for item in row["properties"]}
        if change == "name":
            row["name"] = "unqualified_peer"
        elif change == "label":
            props["LABELS"] = ["core"]
        elif change == "historical_label":
            props["LABELS"].append("historical_5_0_6")
        elif change in ("fixture_owner", "fixture_consumer", "fixture_cleanup", "dependency"):
            key = {"fixture_owner": "FIXTURES_SETUP", "fixture_consumer": "FIXTURES_REQUIRED",
                   "fixture_cleanup": "FIXTURES_CLEANUP", "dependency": "DEPENDS"}[change]
            props[key] = ["unapproved"]
        elif change == "disabled":
            props["DISABLED"] = True
        elif change == "skip":
            props["SKIP_RETURN_CODE"] = 0
        elif change == "historical_caller":
            row["command"] = list(rows(expected)["historical_5_0_6_query_checkpoint"]["command"])
        else:
            program = ROOT / JOIN
            row["command"] = [sys.executable, str(program)]
        row["properties"] = [{"name": key, "value": value} for key, value in props.items()]
        try:
            restore_registry(bad, build, profile)
        except (RuntimeError, ValueError):
            refused.append(change)
        else:
            raise RuntimeError("An independent-row corruption was admitted: " + change)
    wrapped_positive = copy.deepcopy(expected)
    wrapped_peer = copy.deepcopy(peer)
    wrapped_peer["name"] = "migration_8_2_0_independent_wrapped_positive"
    wrapped_peer["command"] = [sys.executable, "-B", str(RUNNER), "--", sys.executable, "-c", "pass"]
    wrapped_positive["tests"].append(wrapped_peer)
    require(wrapped_peer["name"] in rows(restore_registry(wrapped_positive, build, profile)),
            "A new independent native test may retain its launcher in a preceding logical view")
    report["independent_current_positive"] = True
    report["independent_current_corruptions_rejected"] = refused
    source_refusals = 0
    source = expected_observer_cmake()
    guard = expected_observer_guard()
    checksum = observer_predecessor()["files"][OBSERVER_CMAKE]["sha256"]
    validate_observer_source(source, checksum)
    validate_observer_guard(guard)
    for body in (None, source.decode(), b"", source + b"\n", source[:-1],
                 source.replace(b"COMMAND teaql_isolated_probe_python", b"COMMAND ${Python3_EXECUTABLE}", 1)):
        try:
            validate_observer_source(body, checksum)
        except (RuntimeError, ValueError):
            source_refusals += 1
        else:
            raise RuntimeError("Observer declaration corruption was admitted")
    for body in (None, guard.decode(), b"", guard + b"\n", guard[:-1],
                 guard.replace(b"elif name == OBSERVER_CMAKE:", b"elif True:", 1)):
        try:
            validate_observer_guard(body)
        except (RuntimeError, ValueError):
            source_refusals += 1
        else:
            raise RuntimeError("Observer source-guard corruption was admitted")
    for bad_checksum in (None, "", "0" * 64):
        try:
            validate_observer_source(source, bad_checksum)
        except (RuntimeError, ValueError):
            source_refusals += 1
        else:
            raise RuntimeError("An unqualified observer declaration predecessor was admitted")
    report["observer_source_positive_decisions"] = 2
    report["observer_source_corruptions_rejected"] = source_refusals
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--profile", choices=("native", "modules_native"), required=True)
    parser.add_argument("--build", type=Path, required=True)
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--registration", action="store_true")
    action.add_argument("--controls", action="store_true")
    args = parser.parse_args()
    validate_sources()
    if args.controls:
        result = controls(args.build, args.profile)
    else:
        document = strict_json(subprocess.check_output(
            ["ctest", "--test-dir", str(args.build), "--show-only=json-v1"], text=True))
        result = validate_registration(document, args.build, args.profile)
    import json
    print(json.dumps(result))
