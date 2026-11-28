"""Exercise actual failed CTest/build capture before deleting disposable products."""
import argparse
import copy
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile
import xml.etree.ElementTree as ET

import historical_query_captured_frontend as frontend
from historical_query_inputs import ROOT, require, strict_json, digest


def validate_failure(value, evidence, build):
    commands = value.get('commands')
    require(type(commands) is list and len(commands) == 3,
            'Keep configure, successful build and failed test outcomes')
    require([item.get('exit_code') for item in commands] == [0, 0, 8],
            'Do not relabel the failed actual CTest invocation')
    require(all(type(item.get('exit_code')) is int for item in commands), 'Outcome codes must be integers')
    for item in commands:
        require(item.get('log_sha256') == digest(evidence / item['log']), 'The actual command output changed')
    require(value.get('build_removed') is True and not build.exists(), 'Disposable build products remain')
    require(set(value.get('binaries', {})) == {'teaql_capture_control'}, 'Keep the successfully built observer identity')
    require(value.get('executed_tests') is None, 'A failed selection cannot claim successful execution')
    require(value.get('selected_tests') == ['capture_failed', 'capture_passed', 'capture_skipped']
            and value.get('fixture_closure') == value['selected_tests'], 'Preserve all selected fixture consumers')
    log = evidence / 'original_LastTest.log'
    require(value.get('executed_command_log_sha256') == digest(log)
            and value.get('captured_command_logs', {}).get(log.name) == digest(log),
            'The actual failed command log must survive cleanup')
    junit = evidence / 'results.xml'
    require(value.get('junit_sha256') == digest(junit), 'Retain actual failure and skip outcomes')
    cases = list(ET.parse(junit).getroot().iter('testcase'))
    require(sorted(case.get('name') for case in cases) == value['fixture_closure']
            and sum(case.find('failure') is not None for case in cases) == 1
            and sum(case.find('skipped') is not None for case in cases) == 1,
            'The deliberately failed fixture must keep its passed, failed and skipped outcomes')
    return value


def controls(record):
    require(not record.exists(), 'Preserve each actual frontend-control invocation')
    record.mkdir(parents=True)
    owned = Path(tempfile.mkdtemp(prefix='teaql_query_failure_capture_controls_'))
    report = {'scope': 'Failure evidence and cleanup controls only; no TeaQL semantic acceptance',
              'optimized': bool(sys.flags.optimize), 'source_sha256': digest(Path(__file__)),
              'frontend_sha256': digest(Path(frontend.__file__)), 'commands': [], 'complete': False}
    try:
        for mode in ['test_failure', 'build_failure']:
            source = owned / mode
            source.mkdir()
            (source / 'CMakePresets.json').write_text(json.dumps({
                'version': 6, 'configurePresets': [{'name': 'native', 'generator': 'Ninja',
                    'binaryDir': '${sourceDir}/build_native_current'}],
                'buildPresets': [{'name': 'native', 'configurePreset': 'native'}]}))
            (source / 'CMakeLists.txt').write_text('''cmake_minimum_required(VERSION 3.28)
project(teaql_query_capture_control LANGUAGES CXX)
enable_testing()
add_executable(teaql_capture_control main.cpp)
target_compile_features(teaql_capture_control PRIVATE cxx_std_20)
add_test(NAME capture_passed COMMAND teaql_capture_control pass)
add_test(NAME capture_failed COMMAND teaql_capture_control fail)
set_tests_properties(capture_failed PROPERTIES FIXTURES_SETUP capture_failure)
add_test(NAME capture_skipped COMMAND teaql_capture_control pass)
set_tests_properties(capture_skipped PROPERTIES FIXTURES_REQUIRED capture_failure)
''')
            (source / 'main.cpp').write_text('''#include <iostream>
#include <string_view>

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "fail") {
        std::cerr << "intentional capture-control failure\\n";
        return 1;
    }
    std::cout << "capture-control success\\n";
    return 0;
}
''' if mode == 'test_failure' else '#error intentional capture-control compile failure\n')
            selected = ['capture_failed', 'capture_passed', 'capture_skipped']
            specification = {'preset': 'native', 'targets': ['teaql_capture_control'],
                             'tests': selected, 'fixture_closure': selected}
            evidence = record / mode
            try:
                frontend.execute_frontend(source, evidence, specification)
            except ValueError:
                pass
            else:
                raise ValueError('The intentionally failing frontend was admitted')
            value = strict_json((evidence / 'report.json').read_text())
            if mode == 'build_failure':
                require(len(value['commands']) == 2 and value['commands'][0]['exit_code'] == 0
                        and value['commands'][1]['exit_code'] != 0
                        and 'binaries' not in value and 'executed_tests' not in value
                        and not (evidence / 'complete_inventory.json.gz').exists()
                        and value['build_removed'] is True,
                        'An unfinished compiler output was consumed or tested')
                report['compile_failure_rejected_before_artifact_use'] = True
                continue
            build = source / 'build_native_current'
            validate_failure(value, evidence, build)
            spec = importlib.util.spec_from_file_location('imported_query_failure_capture_controls', Path(__file__))
            imported = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(imported)
            variants = []
            for key in ['commands', 'binaries', 'captured_command_logs', 'selected_tests', 'fixture_closure']:
                changed = copy.deepcopy(value)
                changed[key] = [] if isinstance(value[key], list) else {}
                variants.append(changed)
            for key in ['build_removed', 'executed_command_log_sha256', 'junit_sha256']:
                changed = copy.deepcopy(value)
                changed[key] = False if key == 'build_removed' else '0' * 64
                variants.append(changed)
            changed = copy.deepcopy(value)
            changed['executed_tests'] = selected
            variants.append(changed)
            for code in [0, True, '8']:
                changed = copy.deepcopy(value)
                changed['commands'][2]['exit_code'] = code
                variants.append(changed)
            rejected = 0
            for module in [sys.modules[__name__], imported]:
                module.validate_failure(value, evidence, build)
                for changed in variants:
                    try:
                        module.validate_failure(changed, evidence, build)
                    except ValueError:
                        rejected += 1
                    else:
                        raise ValueError('Missing or relabelled failure evidence was admitted')
            report['direct_and_imported_corruptions_rejected'] = rejected
            report['failed_ctest_evidence_survives_owned_cleanup'] = True
        report['complete'] = True
    finally:
        report['owned_source_bytes_removed'] = sum(path.stat().st_size for path in owned.rglob('*')
            if path.is_file() and not path.is_symlink())
        shutil.rmtree(owned)
        report['owned_directory_removed'] = not owned.exists()
        (record / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    require(report['complete'] and report['owned_directory_removed'], 'Failure-capture controls are incomplete')
    print(json.dumps(report))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record-directory', type=Path, required=True)
    args = parser.parse_args()
    controls(args.record_directory.resolve())


if __name__ == '__main__':
    main()
