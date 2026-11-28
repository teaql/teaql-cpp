#!/usr/bin/env python3
"""Run the bounded profile selection and record terminal build/test identities."""

import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import subprocess
import sys
import time
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
BASE = ROOT / "measurements/migration/2026_11_23_rust_8_2_0"
PROFILES = {'native': {'directory': 'build_native_current',
            'jobs': 4,
            'count': 68,
            'targets': ['teaql_query_request_8_2_0_tests',
                        'teaql_query_request_8_2_0_probe',
                        'teaql_request_tree_8_2_0_tests',
                        'teaql_statistical_governance_8_2_0_tests',
                        'teaql_statistical_execution_8_2_0_tests',
                        'teaql_data_service_tests',
                        'teaql_data_service_model_tests',
                        'teaql_data_service_scope_tests',
                        'teaql_request_vector_tests',
                        'teaql_sql_projection_scope_tests',
                        'teaql_executor_tests',
                        'teaql_sql_query_tests',
                        'teaql_context_logging_tests',
                        'teaql_log_formatter_tests',
                        'teaql_log_model_tests',
                        'teaql_original_log_privacy_tests',
                        'teaql_context_query_tests',
                        'teaql_entity_query_tests',
                        'teaql_relation_execution_tests',
                        'teaql_relation_hydration_tests',
                        'teaql_relation_enhancement_tests',
                        'teaql_entity_service_tests',
                        'teaql_enhanced_entities_tests',
                        'teaql_entity_stream_tests',
                        'teaql_id_set_page_tests',
                        'teaql_runtime_move_only_tests',
                        'teaql_runtime_completion_tests'],
            'selection': '^(migration_8_2_0_query_request_.*|migration_8_2_0_request_tree_(operations|scopes|identities|tree|diagnostics|ownership|provenance|cache_keys)|migration_8_2_0_statistical_governance_.*|migration_8_2_0_statistical_execution_(list|stream|observed|transaction|membership|cache_privacy|routes|failures|ownership)|data_service_contracts|data_service_model_contracts|data_service_scope_contracts|request_vector_contracts|sql_projection_scope_contracts|executor_spi_contracts|sql_query_executor_contracts|context_logging_contracts|log_formatter_contracts|log_model_contracts|original_runtime_log_privacy_contracts|context_query_contracts|runtime_entity_query_contracts|relation_execution_contracts|relation_hydration_contracts|relation_enhancement_contracts|entity_service_contracts|enhanced_entities_contracts|entity_stream_contracts|id_set_page_contracts|runtime_move_only_query_contracts|runtime_generic_completion_contracts)$'},
 'sanitize': {'directory': 'build_sanitize_current',
              'jobs': 4,
              'count': 50,
              'targets': ['teaql_query_request_8_2_0_tests',
                          'teaql_query_request_8_2_0_probe',
                          'teaql_request_tree_8_2_0_tests',
                          'teaql_statistical_governance_8_2_0_tests',
                          'teaql_statistical_execution_8_2_0_tests',
                          'teaql_data_service_scope_tests',
                          'teaql_sql_projection_scope_tests',
                          'teaql_context_logging_tests',
                          'teaql_original_log_privacy_tests'],
              'selection': '^(migration_8_2_0_query_request_.*|migration_8_2_0_request_tree_(operations|scopes|identities|tree|diagnostics|ownership|provenance|cache_keys)|migration_8_2_0_statistical_governance_.*|migration_8_2_0_statistical_execution_(list|stream|observed|transaction|membership|cache_privacy|routes|failures|ownership)|data_service_scope_contracts|sql_projection_scope_contracts|context_logging_contracts|original_runtime_log_privacy_contracts)$'},
 'modules_native': {'directory': 'build_modules_native',
                    'jobs': 4,
                    'count': 4,
                    'targets': ['teaql_query_request_8_2_0_module_lookup',
                                'teaql_request_tree_8_2_0_module_lookup',
                                'teaql_statistical_execution_8_2_0_module_lookup',
                                'teaql_module_contracts'],
                    'selection': '^(module_migration_8_2_0_query_request_import|module_migration_8_2_0_request_tree_import|module_migration_8_2_0_statistical_execution_import|module_import_contracts)$'}}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def validate_tests(path, profile):
    cases = list(ET.parse(path).getroot().iter("testcase"))
    names = [case.get("name") for case in cases]
    if (len(cases) != profile["count"] or len(set(names)) != len(names)
            or any(not isinstance(name, str) or not re.fullmatch(profile["selection"], name) for name in names)
            or any(case.find("failure") is not None or case.find("error") is not None
                   or case.find("skipped") is not None or case.get("status") not in (None, "run") for case in cases)):
        raise RuntimeError("The profile must execute its complete, unique, non-skipped selection")
    return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile", choices=PROFILES)
    arguments = parser.parse_args()
    profile = PROFILES[arguments.profile]
    freeze_path = BASE / "query_request_source_freeze.json"
    freeze = json.loads(freeze_path.read_text())
    report = {"scope": "Public QueryRequest ownership, SQL request provenance, safe logging and affected regressions; complete migration remains open",
              "profile": arguments.profile, "source_freeze_sha256": digest(freeze_path),
              "commands": [], "tests_passed": 0}
    environment = os.environ.copy()
    if arguments.profile == "sanitize":
        environment.update(ASAN_OPTIONS="detect_leaks=0", UBSAN_OPTIONS="halt_on_error=1")
        report["environment_overrides"] = {name: environment[name] for name in ("ASAN_OPTIONS", "UBSAN_OPTIONS")}
    for name, checksum in freeze["source_hashes"].items():
        if digest(ROOT / name) != checksum:
            raise RuntimeError("The source freeze does not match the profile input")
    junit = BASE / f"query_request_{arguments.profile}.xml"
    commands = [["cmake", "--preset", arguments.profile],
                ["cmake", "--build", "--preset", arguments.profile, "--parallel", str(profile["jobs"]), "--target", *profile["targets"]],
                ["ctest", "--test-dir", profile["directory"], "-R", profile["selection"], "--parallel", "4", "--output-on-failure", "--output-junit", str(junit)]]
    started = time.monotonic()
    code = 1
    try:
        with (BASE / f"query_request_{arguments.profile}.log").open("w") as log:
            for command in commands:
                step = subprocess.run(command, cwd=ROOT, env=environment, stdout=log, stderr=subprocess.STDOUT)
                report["commands"].append({"argv": command, "exit_code": step.returncode})
                if step.returncode:
                    raise RuntimeError(f"Profile {arguments.profile} failed; inspect its retained log")
        cases = validate_tests(junit, profile)
        report["tests_passed"] = len(cases)
        report["test_names"] = [case.get("name") for case in cases]
        report["binaries"] = {target: digest(ROOT / profile["directory"] / ("modules/" if arguments.profile == "modules_native" else "") / target) for target in profile["targets"]}
        code = 0
    finally:
        unchanged = all(digest(ROOT / name) == checksum for name, checksum in freeze["source_hashes"].items())
        report.update(source_hashes_unchanged=unchanged, exit_code=code, seconds=round(time.monotonic() - started, 2))
        (BASE / f"query_request_{arguments.profile}.json").write_text(json.dumps(report, indent=2) + "\n")
        print(json.dumps({key: report[key] for key in ("profile", "tests_passed", "exit_code", "source_hashes_unchanged", "seconds")}))
    if not unchanged:
        raise RuntimeError("A profile input changed during qualification")
    return code


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, RuntimeError, subprocess.SubprocessError, ET.ParseError) as failure:
        print(str(failure), file=sys.stderr)
        raise SystemExit(1)
