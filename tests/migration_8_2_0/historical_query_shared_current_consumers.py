"""Keep actual current Context consumers separate from historical query observers."""
import argparse
import gzip
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_query_complete_routing_preparation import family, inventory
from historical_mutation_values_registration import row_normalizer
from m3_checker_bridge_export_transition import current_sources

CURRENT_NAMES = {
    'native': [
        'derived_query_diagnostics_context_contracts',
        'generated_inherited_json_context_contracts',
        'generated_json_shape_cache_lifetime',
        'generated_json_hydration_context_contracts',
        'json_hydration_context_contracts', 'loaded_row_graph_context_contracts',
        'hydration_flat_facets_context_close', 'graph_relation_facets_context_contracts',
        'hydration_owner_facets_async_context_close', 'relation_planning_extensions_contracts',
        'generated_support_source_context_contracts',
        'expression_diagnostic_text_context_contracts',
        'resolved_query_schema_context_contracts', 'resolved_stream_schema_context_contracts',
        'resolved_dynamic_typed_context_contracts'],
    'modules_native': ['module_resolved_query_schema_context_contracts',
        'module_resolved_stream_schema_context_contracts',
        'module_resolved_dynamic_typed_context_contracts'],
}
BUILD_NAMES = {'native': 'build_native_current', 'modules_native': 'build_modules_native'}


def before(profile):
    require(profile in CURRENT_NAMES, 'Explicit current frontend required')
    report = strict_json((BASE / f'historical_query_complete_current_{profile}_before.json').read_text())
    path = ROOT / report['inventory_path']
    require(digest(path) == report['inventory_sha256'], 'Complete predecessor registration changed')
    return inventory(strict_json(gzip.decompress(path.read_bytes()).decode()))


def classify(document, profile, build):
    require(profile in CURRENT_NAMES, 'Explicit current frontend required')
    original = before(profile)
    actual = inventory(document)
    selected = next(value for value in family()['profiles'] if value['preset'] == profile)
    targets, observers = set(selected['targets']), set(selected['tests'])
    outside = sorted(name for name, row in actual.items()
        if name not in observers and row.get('command')
        and Path(row['command'][0]).name in targets)
    require(outside == sorted(CURRENT_NAMES[profile]),
            'Every nonhistorical consumer of an original observer target must remain current')
    normalize = row_normalizer(build, sys.executable)
    expected_normalize = row_normalizer(ROOT / BUILD_NAMES[profile], sys.executable)
    for name in outside:
        require(name in original and normalize(actual[name]) == expected_normalize(original[name]),
                'A shared current consumer changed its actual command/properties: ' + name)
    current_targets = sorted({Path(actual[name]['command'][0]).name for name in outside})
    return {'profile': profile, 'current_checks': outside, 'current_targets': current_targets,
        'historical_only_targets': sorted(targets - set(current_targets)),
        'shared_targets_must_compile_against_current_runtime': True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', choices=list(CURRENT_NAMES), required=True)
    parser.add_argument('--record-directory', type=Path, required=True)
    args = parser.parse_args()
    require(os.environ.get('CC'), 'Activate the locked toolchain')
    build = ROOT / BUILD_NAMES[args.profile]
    record = args.record_directory.resolve()
    record.mkdir(parents=True, exist_ok=True)
    require(not (record / 'report.json').exists(), 'Preserve existing current consumer evidence')
    started = time.monotonic()
    report = {'schema': 'teaql.cpp.historical_query_shared_current_consumers.v1',
        'profile': args.profile, 'complete': False, 'commands': [],
        'collector_sha256': digest(Path(__file__)),
        'source_before': current_sources(), 'free_bytes_before': shutil.disk_usage(ROOT).free,
        'whole_stage_complete': False, 'whole_goal_complete': False,
        'full_ctest_fixture_closure_qualified': False,
        'scope': 'Actual shared current binary commands; source fixture requalification remains separate'}
    def run(argv, name):
        log = record / (name + '.log')
        with log.open('w') as output:
            result = subprocess.run(argv, cwd=ROOT, stdout=output, stderr=subprocess.STDOUT)
        report['commands'].append({'argv': argv, 'exit_code': result.returncode,
            'log': str(log.relative_to(ROOT)), 'log_sha256': digest(log)})
        require(result.returncode == 0, 'Current shared consumer command failed: ' + name)
    try:
        run(['cmake', '--preset', args.profile], 'configure')
        data = subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'], text=True)
        (record / 'inventory.json').write_text(data)
        document = strict_json(data)
        report.update(classify(document, args.profile, build))
        report['inventory_sha256'] = digest(record / 'inventory.json')
        jobs = '1' if args.profile == 'modules_native' else '2'
        run(['cmake', '--build', '--preset', args.profile, '-j', jobs, '--target'] + report['current_targets'], 'build')
        rows = inventory(document)
        binary_paths = {Path(rows[name]['command'][0]).name: Path(rows[name]['command'][0])
                        for name in report['current_checks']}
        require(set(binary_paths) == set(report['current_targets']), 'Every current target needs its actual executable')
        report['binaries'] = {name: {'path': str(path), 'sha256': digest(path), 'bytes': path.stat().st_size}
                              for name, path in binary_paths.items()}
        for name in report['current_checks']:
            run(rows[name]['command'], name)
        require(report['source_before'] == current_sources(), 'Production changed during current execution')
        report.update(complete=True, passed=len(report['current_checks']), production_sources_unchanged=True)
    finally:
        report.update(seconds=round(time.monotonic() - started, 2),
                      free_bytes_after=shutil.disk_usage(ROOT).free,
                      stable_supported_build_retained=True)
        (record / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({'current_checks_passed': report['passed'], 'current_targets': len(report['current_targets']),
                      'source_fixture_requalification_still_required': True}))


if __name__ == '__main__':
    main()
