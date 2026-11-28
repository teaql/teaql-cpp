"""Exercise supplementary receipt, route and source decisions in both Python modes."""
import argparse
import copy
import gzip
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import historical_query_active_routing as preceding
import historical_sql_query_admission as admission
import historical_sql_query_routing as routing
from historical_query_inputs import ROOT, BASE, require, strict_json, digest


def controls():
    result = {'complete': False, 'optimized': bool(sys.flags.optimize), 'admissions': 0,
        'imported_refusals': 0, 'cli_admissions': 0, 'cli_refusals': 0,
        'current_runtime_acceptance': False, 'whole_goal_complete': False}

    def rejected(action):
        try:
            action()
        except ValueError:
            result['imported_refusals'] += 1
        else:
            raise RuntimeError('A corrupted supplementary SQL-query contract was admitted')

    for profile, build in [('native', 'build_native_current'), ('modules_native', 'build_modules_native')]:
        value = admission.report(profile)
        admission.validate(value, profile)
        result['admissions'] += 1
        for key, replacement in [('complete', False), ('observations', 766), ('cpp_commit', '0' * 40),
            ('current_runtime_acceptance', True), ('whole_goal_complete', True)]:
            bad = copy.deepcopy(value)
            bad[key] = replacement
            rejected(lambda bad=bad: admission.validate(bad, profile))
        rejected(lambda: admission.validate(value, profile, 'invented_query_check'))
        raw = subprocess.check_output(['ctest', '--test-dir', str(ROOT / build), '--show-only=json-v1'], text=True)
        document = strict_json(raw)
        preceding.validate_registration(document, ROOT / build, profile)
        result['admissions'] += 1
        restored = routing.rows(preceding.restore_parent_inventory(document, ROOT / build, profile))
        name_list = ['sql_query_rust_parity'] + (['module_sql_query_rust_parity'] if profile == 'modules_native' else [])
        parent = routing.rows(strict_json(gzip.decompress(
            (ROOT / routing.predecessor()['inventories'][profile]['path']).read_bytes()).decode()))
        require(all(restored[name] == parent[name] for name in name_list),
                'Earlier registry consumers must receive their exact preceding SQL routes')
        result['admissions'] += 1
        name = 'module_sql_query_rust_parity' if profile == 'modules_native' else 'sql_query_rust_parity'
        for kind in ['command', 'fixture', 'labels', 'disabled', 'skip', 'duplicate', 'missing']:
            bad = copy.deepcopy(document)
            row = next(row for row in bad['tests'] if row['name'] == name)
            if kind == 'command':
                row['command'].append('--unqualified')
            elif kind == 'duplicate':
                bad['tests'].append(copy.deepcopy(row))
            elif kind == 'missing':
                bad['tests'].remove(row)
            else:
                key, replacement = {'fixture': ('FIXTURES_REQUIRED', []), 'labels': ('LABELS', []),
                    'disabled': ('DISABLED', True), 'skip': ('SKIP_RETURN_CODE', 0)}[kind]
                row['properties'] = [entry for entry in row['properties'] if entry['name'] != key]
                row['properties'].append({'name': key, 'value': replacement})
            rejected(lambda bad=bad: preceding.validate_registration(bad, ROOT / build, profile))
        program = ROOT / 'tests/migration_8_2_0/historical_sql_query_admission.py'
        command = [sys.executable, '-B'] + (['-O'] if sys.flags.optimize else []) + [str(program)]
        for arguments, expected_success in [(['--profile', profile, '--check-test', name], True),
            (['--profile', profile, '--check-test', 'invented_query_check'], False)]:
            executed = subprocess.run(command + arguments, cwd=ROOT, text=True, capture_output=True)
            require((executed.returncode == 0) is expected_success, 'An actual receipt CLI decision differs')
            if expected_success:
                require(strict_json(executed.stdout)['historical_observations'] == 767,
                        'The real CLI must validate the complete original corpus')
                result['cli_admissions'] += 1
            else:
                require('unknown or unexecuted SQL-query test' in executed.stderr,
                        'The invalid CLI must fail for its intended selection')
                result['cli_refusals'] += 1
    for name, image in routing.predecessor()['files'].items():
        body = (ROOT / name).read_bytes()
        routing.validate_source_transition(name, body, image['sha256'])
        result['admissions'] += 1
        rejected(lambda: routing.validate_source_transition(name, body + b'\n', image['sha256']))
        rejected(lambda: routing.validate_source_transition(name, body, '0' * 64))
    from historical_query_current_bindings import pinned_inputs
    current = pinned_inputs()
    require(len(current['production_sha256']) == 497 and len(current['acceptance_sha256']) == 716,
            'Keep the full current runtime and preceding acceptance inventory')
    result['admissions'] += 1
    original = admission.report('native')
    artifacts = admission.pinned()['profiles']['native']['artifact_sha256']
    with tempfile.TemporaryDirectory(prefix='teaql_historical_sql_query_controls_') as temporary:
        owned = Path(temporary)
        for name in artifacts:
            destination = owned / name
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / name, destination)
        admission.validate(original, 'native', root=owned)
        result['admissions'] += 1
        name = next(name for name in artifacts if name.endswith('original_LastTest.log'))
        path = owned / name
        body = path.read_bytes()
        path.write_bytes(body + b'\ncorruption\n')
        rejected(lambda: admission.validate(original, 'native', root=owned))
        path.unlink()
        rejected(lambda: admission.validate(original, 'native', root=owned))
        path.symlink_to(ROOT / name)
        rejected(lambda: admission.validate(original, 'native', root=owned))
    result.update(complete=True, owned_directory_removed=not owned.exists(),
        source_sha256={name: digest(ROOT / name) for name in routing.TRANSFORMS})
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--record', type=Path, required=True)
    args = parser.parse_args()
    require(not args.record.exists(), 'Preserve the complete preceding control run')
    result = controls()
    args.record.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result))


if __name__ == '__main__':
    main()
