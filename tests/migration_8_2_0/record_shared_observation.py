"""Run current shared observation CTest registrations through either real frontend."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import time
import xml.etree.ElementTree as ET

from shared_observation_contract import ROOT, CORPUS, FIXTURE, digest, strict_json
from historical_query_inputs import require
from m3_checker_bridge_export_transition import current_sources


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', choices=['native', 'modules_native'], required=True)
    parser.add_argument('--record-directory', type=Path, required=True)
    args = parser.parse_args()
    require(os.environ.get('CC'), 'Activate the locked toolchain before compilation')
    module = args.profile == 'modules_native'
    build = ROOT / ('build_modules_native' if module else 'build_native_current')
    binary_dir = build / 'modules' if module else build
    target = 'teaql_' + ('module_' if module else '') + 'shared_observation_8_2_0_probe'
    prefix = ('module_' if module else '') + 'migration_8_2_0_shared_observation_'
    names = sorted(prefix + mode + '_' + kind for mode in ['ordinary', 'optimized']
                   for kind in (['differential'] if module else ['differential', 'controls']))
    evidence = args.record_directory.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    require(not (evidence / 'report.json').exists(), 'Preserve the preceding execution')
    inputs = [CORPUS, FIXTURE, Path(__file__),
        ROOT / 'tests/migration_8_2_0/shared_observation_probe.cpp',
        ROOT / 'tests/migration_8_2_0/shared_observation_contract.py',
        ROOT / 'tests/migration_8_2_0/shared_observation_controls.py',
        ROOT / 'tests/migration_8_2_0/compare_shared_observation.py',
        ROOT / 'cmake/shared_observation_8_2_0.cmake',
        ROOT / 'cmake/shared_observation_modules_8_2_0.cmake',
        ROOT / 'modules/contracts.json', ROOT / 'modules/CMakeLists.txt',
        ROOT / 'tests/migration_8_2_0/CMakeLists.txt', ROOT / 'CMakePresets.json']
    source = {str(p.relative_to(ROOT)): digest(p) for p in inputs}
    started = time.monotonic()
    report = {'schema': 'teaql.cpp.shared_observation_profile.v1', 'complete': False,
        'profile': args.profile, 'selected_tests': names, 'target': target, 'commands': [],
        'production_sha256': current_sources(), 'input_sha256': source,
        'free_bytes_before': shutil.disk_usage(ROOT).free,
        'whole_stage_complete': False, 'whole_goal_complete': False}
    def run(argv, name):
        logfile = evidence / (name + '.log')
        with logfile.open('w') as output:
            result = subprocess.run(argv, cwd=ROOT, stdout=output, stderr=subprocess.STDOUT)
        report['commands'].append({'argv': argv, 'exit_code': result.returncode,
            'log': str(logfile.relative_to(ROOT)), 'log_sha256': digest(logfile)})
        require(result.returncode == 0, 'Shared observation command failed: ' + name)
    try:
        run(['cmake', '--preset', args.profile], 'configure')
        run(['cmake', '--build', '--preset', args.profile, '-j', '1' if module else '2',
             '--target', target], 'build')
        executable = binary_dir / target
        report['binary'] = {'path': str(executable), 'sha256': digest(executable),
                            'bytes': executable.stat().st_size}
        if module:
            run(['python3', '-B', 'scripts/verify_module_consumers.py',
                 '--build-dir', str(build)], 'canonical_bodies')
        inventory = subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'], text=True)
        (evidence / 'inventory.json').write_text(inventory)
        tests = {row['name']: row for row in strict_json(inventory)['tests']}
        require(set(names) <= set(tests), 'The complete current observation selection is required')
        for name in names:
            properties = {p['name']: p['value'] for p in tests[name]['properties']}
            require(not properties.get('DISABLED') and not properties.get('FIXTURES_REQUIRED')
                    and 'SKIP_RETURN_CODE' not in properties, 'No source gate or case may be skipped')
        pattern = '^(' + '|'.join(names) + ')$'
        run(['ctest', '--test-dir', str(build), '-R', pattern, '--output-on-failure',
             '--output-junit', str(evidence / 'results.xml'), '-j', '2'], 'ctest')
        cases = ET.parse(evidence / 'results.xml').getroot().findall('.//testcase')
        require(sorted(case.get('name') for case in cases) == names
                and all(case.find('failure') is None and case.find('skipped') is None for case in cases),
                'Every registered observation check must actually pass')
        report['comparisons'] = {}
        for mode in ['ordinary', 'optimized']:
            path = binary_dir / ('shared_observation_' + mode + '.json')
            value = strict_json(path.read_text())
            require(value['accepted_cases'] == value['case_count'] == 840
                    and value['exact_matches'] == 808 and value['approved_exception_matches'] == 32
                    and value['mismatches'] == [] and len(value['candidate_observations']) == 840
                    and value['candidate_sha256'] == digest(executable), 'Complete exact/exception results required')
            retained = evidence / (mode + '_comparison.json')
            shutil.copyfile(path, retained)
            report['comparisons'][mode] = {'path': str(retained.relative_to(ROOT)), 'sha256': digest(retained),
                'exact': 808, 'approved_cleanup_exceptions': 32}
            path.unlink()
        require(report['production_sha256'] == current_sources()
                and source == {str(p.relative_to(ROOT)): digest(p) for p in inputs},
                'Production or observation inputs changed during execution')
        report.update(complete=True, tests_passed=len(names), fixture_closure=names,
            junit_sha256=digest(evidence / 'results.xml'), inventory_sha256=digest(evidence / 'inventory.json'),
            production_sources_unchanged=True, stable_supported_build_retained=True)
    finally:
        report.update(seconds=round(time.monotonic() - started, 2),
                      free_bytes_after=shutil.disk_usage(ROOT).free)
        (evidence / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({'profile': args.profile, 'checks_passed': report['tests_passed'],
                      'observations': 840, 'exact': 808, 'approved_exceptions': 32}))


if __name__ == '__main__':
    main()
