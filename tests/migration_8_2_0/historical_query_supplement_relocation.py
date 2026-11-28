"""Verify historical admission in a separate checkout with a changed active source file."""
import argparse
import gzip
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from historical_query_inputs import ROOT, BASE, require, digest
from historical_query_source_objects import CPP


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record-directory', type=Path, required=True)
    args = parser.parse_args()
    evidence = args.record_directory.resolve()
    require(not evidence.exists(), 'Preserve the separate source-location qualification')
    evidence.mkdir(parents=True)
    (evidence / 'collector.py').write_bytes(Path(__file__).read_bytes())
    owned = Path(tempfile.mkdtemp(prefix='teaql_query_receipt_relocation_'))
    checkout = owned / 'checkpoint'
    record = {'scope': 'Historical receipt portability and active/reference isolation; no runtime execution',
        'cpp_commit': CPP, 'collector_sha256': digest(Path(__file__)), 'owned_directory': str(owned),
        'commands': [], 'results': [], 'whole_stage_complete': False, 'whole_goal_complete': False}
    attached, copies, changed, references = False, [], {}, []
    try:
        with (evidence / 'checkout.log').open('w') as output:
            result = subprocess.run(['git', 'worktree', 'add', '--detach', str(checkout), CPP], cwd=ROOT,
                                    stdout=output, stderr=subprocess.STDOUT)
        require(result.returncode == 0, 'Create the exact separately owned original source checkout')
        attached = True
        require(not subprocess.check_output(['git', '-C', str(checkout), 'status', '--porcelain'], text=True),
                'The original source-location checkout must start clean')
        source_dir = checkout / 'tests/migration_8_2_0'
        require(not source_dir.exists(), 'The owned control-source directory must be new')
        source_dir.mkdir()
        for source in sorted((ROOT / 'tests/migration_8_2_0').glob('*.py')):
            destination = source_dir / source.name
            shutil.copyfile(source, destination)
            copies.append(destination)
        paths = [BASE / 'historical_query_original_native_location_supplement',
                 BASE / 'historical_query_family_inventory.json',
                 BASE / 'historical_query_original_native/native/complete_inventory.json.gz']
        for source in paths:
            destination = checkout / source.relative_to(ROOT)
            require(not destination.exists(), 'Do not overwrite original source-location fixture data')
            destination.parent.mkdir(parents=True, exist_ok=True)
            if source.is_dir():
                shutil.copytree(source, destination)
            else:
                shutil.copyfile(source, destination)
            copies.append(destination)
        reference = checkout / '.reference/teaql-rs'
        require(not reference.exists(), 'The original source reference must be an explicit new link')
        reference.parent.mkdir(exist_ok=True)
        reference.symlink_to(ROOT / '.reference/teaql-rs', target_is_directory=True)
        references.append(reference)
        active = checkout / 'teaql_runtime/tests/dynamic_relation_tests.cpp'
        changed[active] = (active.read_bytes(), active.stat().st_mode)
        active.write_text('// Deliberate active-tree change: historical evidence must use immutable original Git objects.\n')
        record['deliberately_changed_active_source'] = str(active.relative_to(checkout))
        record['active_source_sha256'] = digest(active)
        for mode in ['ordinary', 'optimized']:
            command = [sys.executable, '-B', *(['-O'] if mode == 'optimized' else []),
                       str(source_dir / 'historical_query_supplement_contract.py')]
            with (evidence / (mode + '.stdout')).open('w') as output, (evidence / (mode + '.stderr')).open('w') as error:
                process = subprocess.run(command, cwd=checkout, env=dict(os.environ, PYTHONDONTWRITEBYTECODE='1'),
                                         stdout=output, stderr=error)
            record['commands'].append({'argv': command, 'exit_code': process.returncode,
                'stdout_sha256': digest(evidence / (mode + '.stdout')),
                'stderr_sha256': digest(evidence / (mode + '.stderr'))})
            require(process.returncode == 0, 'The historical supplement rejected a different active source location: ' + mode)
            result = json.loads((evidence / (mode + '.stdout')).read_text())
            require(result['separately_passed_checks'] == 21 and result['original_cpp_source_objects'] == 4286
                    and result['full_parent_original_run_admitted'] is False
                    and result['current_runtime_acceptance'] is False,
                    'Historical portability must not become current runtime acceptance')
            record['results'].append(result)
        record['complete'] = True
    finally:
        for path, (data, mode) in changed.items():
            path.write_bytes(data)
            path.chmod(mode)
        for path in references:
            require(path.is_symlink() and path.resolve() == (ROOT / '.reference/teaql-rs').resolve(),
                    'The owned source reference link changed')
            path.unlink()
        references_dir = checkout / '.reference'
        if references_dir.is_dir() and not any(references_dir.iterdir()):
            references_dir.rmdir()
        for path in reversed(copies):
            if path.is_dir():
                shutil.rmtree(path)
            elif path.exists():
                path.unlink()
        for directory in [checkout / 'tests/migration_8_2_0', checkout / 'measurements/migration/2026_11_23_rust_8_2_0/historical_query_original_native/native',
                          checkout / 'measurements/migration/2026_11_23_rust_8_2_0/historical_query_original_native',
                          checkout / 'measurements/migration/2026_11_23_rust_8_2_0', checkout / 'measurements/migration']:
            if directory.is_dir() and not any(directory.iterdir()):
                directory.rmdir()
        if attached:
            record['checkpoint_clean'] = not subprocess.check_output(
                ['git', '-C', str(checkout), 'status', '--porcelain', '--untracked-files=all'], text=True)
            record['nested_repositories_absent'] = not any(path != checkout / '.git' for path in checkout.rglob('.git'))
            require(record['checkpoint_clean'] and record['nested_repositories_absent'],
                    'Preserve unexpected source before source-location fixture cleanup')
            record['owned_source_bytes_removed'] = sum(path.stat().st_size for path in checkout.rglob('*')
                if path.is_file() and not path.is_symlink())
            subprocess.run(['git', 'worktree', 'remove', str(checkout)], cwd=ROOT, check=True)
        record['worktree_removed'] = not checkout.exists()
        if record['worktree_removed']:
            shutil.rmtree(owned)
        record['owned_directory_removed'] = not owned.exists()
        (evidence / 'report.json').write_text(json.dumps(record, indent=2) + '\n')
    require(record.get('complete') is True and record['owned_directory_removed'],
            'The separate original source-location qualification is incomplete')
    print(json.dumps({'ordinary_and_optimized_relocated_admission': True,
        'active_source_not_used_as_historical_reference': True, 'owned_directory_removed': True}))


if __name__ == '__main__':
    main()
