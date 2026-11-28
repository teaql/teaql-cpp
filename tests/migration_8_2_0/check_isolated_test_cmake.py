"""Verify real CMake/CTest registration and execution through the isolation helper."""

import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET


ROOT = Path(__file__).resolve().parents[2]


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def quote(value):
    delimiter = "========"
    while "]" + delimiter + "]" in str(value):
        delimiter += "="
    return "[" + delimiter + "[" + str(value) + "]" + delimiter + "]"


def check():
    with tempfile.TemporaryDirectory(prefix="teaql_isolated_cmake_controls_") as directory:
        base = Path(directory)
        source = base / "source"
        source.mkdir()
        (source / "scripts").mkdir()
        (source / "scripts/run_isolated_test.py").symlink_to(ROOT / "scripts/run_isolated_test.py")
        probe = source / "probe.py"
        probe.write_text(
            "from pathlib import Path\n"
            "import json,os,sys\n"
            "Path('owned_file').write_text('test data')\n"
            "print(json.dumps({'cwd':str(Path.cwd()),'args':sys.argv[1:],\n"
            "                  'environment':os.getenv('TEAQL_ISOLATED_CMAKE_WITNESS')}))\n"
        )
        literal_arguments = ["", "two words", "literal;semicolon", "bracket]========]", "--option"]
        arguments = " ".join(quote(arg) for arg in [str(probe)] + literal_arguments)
        (source / "CMakeLists.txt").write_text(
            "cmake_minimum_required(VERSION 4.4)\n"
            "project(isolated_test_controls LANGUAGES NONE)\n"
            "include(CTest)\n"
            "set(Python3_Interpreter_FOUND TRUE)\n"
            "set(Python3_EXECUTABLE " + quote(sys.executable) + ")\n"
            "include(" + quote(ROOT / "cmake/isolated_tests.cmake") + ")\n"
            "add_executable(probe_python IMPORTED)\n"
            "set_property(TARGET probe_python PROPERTY IMPORTED_LOCATION " + quote(sys.executable) + ")\n"
            "teaql_isolated_add_test(NAME by_target COMMAND probe_python " + arguments + ")\n"
            "set_tests_properties(by_target PROPERTIES FIXTURES_SETUP isolation_fixture TIMEOUT 15\n"
            " ENVIRONMENT TEAQL_ISOLATED_CMAKE_WITNESS=preserved LABELS current_isolation)\n"
            "teaql_isolated_add_test(NAME by_generator_expression COMMAND $<TARGET_FILE:probe_python> "
            + arguments + ")\n"
            "set_tests_properties(by_generator_expression PROPERTIES FIXTURES_REQUIRED isolation_fixture\n"
            " TIMEOUT 15 ENVIRONMENT TEAQL_ISOLATED_CMAKE_WITNESS=preserved LABELS current_isolation)\n"
            "teaql_isolated_add_test(NAME external_command COMMAND " + quote(sys.executable) + " "
            + arguments + ")\n"
            "set(TEAQL_ISOLATE_NATIVE_TESTS OFF)\n"
            "teaql_isolated_add_test(NAME disabled COMMAND probe_python " + arguments + ")\n"
            "set(TEAQL_ISOLATE_NATIVE_TESTS ON)\n"
            "add_executable(launcher_python IMPORTED)\n"
            "set_property(TARGET launcher_python PROPERTY IMPORTED_LOCATION " + quote(sys.executable) + ")\n"
            "teaql_isolated_configure_target(launcher_python)\n"
            "add_test(NAME builtin_launcher COMMAND launcher_python " + arguments + ")\n"
            "set_tests_properties(builtin_launcher PROPERTIES TIMEOUT 15\n"
            " ENVIRONMENT TEAQL_ISOLATED_CMAKE_WITNESS=preserved)\n"
            "add_test(NAME observer_parent COMMAND teaql_isolated_probe_python " + arguments + ")\n"
            "set_tests_properties(observer_parent PROPERTIES TIMEOUT 15\n"
            " ENVIRONMENT TEAQL_ISOLATED_CMAKE_WITNESS=preserved)\n"
            "set(CMAKE_CROSSCOMPILING TRUE)\n"
            "teaql_isolated_add_test(NAME cross_command COMMAND probe_python " + arguments + ")\n"
        )
        build = base / "build"
        configured = subprocess.run(["cmake", "-S", str(source), "-B", str(build), "-G", "Ninja"],
                                    text=True, capture_output=True, timeout=60)
        require(configured.returncode == 0, "CMake isolation controls failed: " + configured.stderr)
        process = subprocess.run(["ctest", "--test-dir", str(build), "--show-only=json-v1"],
                                 text=True, capture_output=True, timeout=30)
        require(process.returncode == 0, "CTest could not report isolation controls")
        rows = {row["name"]: row for row in json.loads(process.stdout)["tests"]}
        require(set(rows) == {"by_target", "by_generator_expression", "external_command", "disabled", "cross_command", "builtin_launcher", "observer_parent"},
                "Isolation changed the test-name set")
        wrapped = [sys.executable, "-B", str(source / "scripts/run_isolated_test.py"), "--",
                   sys.executable, str(probe)] + literal_arguments
        ordinary = [sys.executable, str(probe)] + literal_arguments
        for name, row in rows.items():
            require(row["command"] == (wrapped if name.startswith("by_") or name in ("builtin_launcher", "observer_parent") else ordinary),
                    "Test command/arguments changed: " + name)
        properties = {p["name"]: p["value"] for p in rows["by_target"]["properties"]}
        require(properties["FIXTURES_SETUP"] == ["isolation_fixture"]
                and properties["ENVIRONMENT"] == ["TEAQL_ISOLATED_CMAKE_WITNESS=preserved"]
                and properties["TIMEOUT"] == 15.0 and properties["LABELS"] == ["current_isolation"],
                "Isolation changed test properties")
        junit = base / "result.xml"
        process = subprocess.run(["ctest", "--test-dir", str(build), "--parallel", "2",
                                  "--output-on-failure", "--output-junit", str(junit)],
                                 text=True, capture_output=True, timeout=60)
        require(process.returncode == 0, "Isolated CTest execution failed: " + process.stdout + process.stderr)
        observed = {}
        for item in ET.parse(junit).getroot().findall("testcase"):
            require(item.get("status") == "run" and item.find("failure") is None, "CTest child failed")
            observed[item.get("name")] = json.loads(item.findtext("system-out"))
        require(set(observed) == set(rows), "Incomplete executed CTest controls")
        for name, value in observed.items():
            require(value["args"] == literal_arguments, "Executed child arguments changed")
            if name.startswith("by_") or name in ("builtin_launcher", "observer_parent"):
                require(not Path(value["cwd"]).exists() and value["cwd"] != str(build),
                        "Wrapped child directory was shared or retained")
                require(value["environment"] == "preserved", "Fixture environment was not preserved")
            else:
                require(value["cwd"] == str(build), "External/disabled/cross execution changed")
        require(observed["by_target"]["cwd"] != observed["by_generator_expression"]["cwd"],
                "Separate registered tests shared a temporary directory")
        for variant in ("disabled", "cross"):
            variant_source = base / ("source_" + variant)
            variant_source.mkdir()
            setup = "set(TEAQL_ISOLATE_NATIVE_TESTS OFF)\n" if variant == "disabled" else "set(CMAKE_CROSSCOMPILING TRUE)\n"
            (variant_source / "CMakeLists.txt").write_text(
                "cmake_minimum_required(VERSION 4.4)\nproject(observer_opt_out LANGUAGES NONE)\n"
                "include(CTest)\nset(Python3_Interpreter_FOUND TRUE)\n"
                "set(Python3_EXECUTABLE " + quote(sys.executable) + ")\n" + setup +
                "include(" + quote(ROOT / "cmake/isolated_tests.cmake") + ")\n"
                "add_test(NAME observer_opt_out COMMAND teaql_isolated_probe_python " + arguments + ")\n")
            variant_build = base / ("build_" + variant)
            process = subprocess.run(["cmake", "-S", str(variant_source), "-B", str(variant_build), "-G", "Ninja"],
                                     text=True, capture_output=True, timeout=60)
            require(process.returncode == 0, "Observer opt-out configuration failed: " + process.stderr)
            process = subprocess.run(["ctest", "--test-dir", str(variant_build), "--show-only=json-v1"],
                                     text=True, capture_output=True, timeout=30)
            require(process.returncode == 0 and json.loads(process.stdout)["tests"][0]["command"] == ordinary,
                    "Disabled/cross observer command changed")
            variant_junit = base / (variant + ".xml")
            process = subprocess.run(["ctest", "--test-dir", str(variant_build), "--output-junit", str(variant_junit)],
                                     text=True, capture_output=True, timeout=30)
            require(process.returncode == 0, "Disabled/cross observer execution failed")
            value = json.loads(ET.parse(variant_junit).getroot().find("testcase").findtext("system-out"))
            require(value["cwd"] == str(variant_build) and value["args"] == literal_arguments,
                    "Disabled/cross observer did not preserve its ordinary execution")
    return {"complete": True, "registered_tests": 7, "executed_tests": 9,
            "disabled_and_cross_observer_variants_passed": True,
            "fixture_properties_preserved": True, "arguments_preserved": True,
            "external_disabled_cross_commands_unchanged": True, "temporary_outputs_removed": True}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    report = check()
    if args.output:
        args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report))
