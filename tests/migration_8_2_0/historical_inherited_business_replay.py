"""Execute the complete historical inherited Business-ID frontend closures."""
import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

import historical_entity_runtime as audit
import historical_logging as original
import historical_query_read_view as read_view
from historical_inmemory import fixture_closure
from historical_query_inputs import BASE, ROOT, digest, require, strict_json

COMPARISONS = [
    'inherited_business_extensions_rust_parity',
    'inherited_business_governed_rust_parity',
    'inherited_business_update_rust_parity',
]
TARGETS = [
    'teaql_inherited_business_extensions_probe',
    'teaql_inherited_business_governed_probe',
    'teaql_inherited_business_update_probe',
]
LOCATION_SCRIPTS = [
    'scripts/archive_driver_provenance_5_0_6.py',
    'scripts/inherited_business_driver_provenance_5_0_6.py',
    'tests/parity/verify_inherited_business_driver_controls_5_0_6.py',
]
SUPPORT = [
    'historical_entity_runtime.py', 'historical_logging.py',
    'historical_inmemory.py', 'historical_query_inputs.py',
    'historical_query_read_view.py',
]


def location_source(directory, checkout, origin=ROOT):
    entry = 'scripts/inherited_business_driver_provenance_5_0_6.py'
    before, after = checkout / entry, origin / entry
    code = '''
_teaql_inherited_before = BEFORE
_teaql_inherited_after = AFTER
_teaql_inherited_output = OUTPUT
def _teaql_inherited_location(event, args):
    if event == 'exec' and args[0].co_filename == _teaql_inherited_before:
        matches = [(name, module) for name, module in list(sys.modules.items())
                   if name in ('__main__', 'inherited_business_driver_provenance_5_0_6')
                   and getattr(module, '__file__', None) == _teaql_inherited_before]
        if len(matches) != 1:
            raise RuntimeError('Unexpected inherited validator module location')
        name, module = matches[0]
        module.__file__ = _teaql_inherited_after
        target = pathlib.Path(_teaql_inherited_output) / ('inherited_location_' + str(os.getpid()) + '_' + name + '.json')
        target.write_text(json.dumps({'module': name, 'before': _teaql_inherited_before,
                                     'after': module.__file__, 'original_source_unchanged': True}))
sys.addaudithook(_teaql_inherited_location)
'''.replace('BEFORE', repr(str(before))).replace('AFTER', repr(str(after))).replace('OUTPUT', repr(str(directory)))
    return code


def install_location(directory, checkout):
    entry = 'scripts/inherited_business_driver_provenance_5_0_6.py'
    before, after = checkout / entry, ROOT / entry
    require(before.read_bytes() == after.read_bytes(), 'Keep the original location-sensitive script exact')
    code = location_source(directory, checkout)
    with (directory / 'sitecustomize.py').open('a') as output:
        output.write(code)
    return {'entry': entry, 'before': str(before), 'after': str(after),
            'source_sha256': digest(after), 'adapter_source': code,
            'adapter_sha256': hashlib.sha256(code.encode()).hexdigest(),
            'original_source_unchanged': True}


def specification(profile):
    require(profile in ['native', 'modules_native'], 'Select an exact original frontend')
    module = profile == 'modules_native'
    inventory_name = ('historical_query_complete_original_modules_native/modules_native/'
                      'complete_inventory.json.gz' if module else
                      'historical_query_original_native/native/complete_inventory.json.gz')
    inventory = BASE / inventory_name
    document = strict_json(gzip.decompress(inventory.read_bytes()).decode())
    tests = ['module_' + name for name in COMPARISONS] if module else COMPARISONS + [
        'parity_inherited_business_cli_source_controls',
        'inherited_business_cli_source_rust_parity',
        'parity_inherited_business_driver_controls',
        'parity_inherited_business_assert_rewrite',
    ]
    return {'preset': profile, 'tests': tests,
            'targets': [name.replace('teaql_', 'teaql_module_', 1) for name in TARGETS]
            if module else TARGETS,
            'fixture_closure': fixture_closure(document, tests)}


def replay(profile, evidence):
    require(not evidence.exists(), 'Preserve every preceding original execution')
    require(shutil.disk_usage(ROOT).free > 10 * 1024 ** 3, 'Original execution needs owned build space')
    for key, commit in [('teaql-rs', original.RUST), ('teaql_code_gen', original.GENERATOR)]:
        reference = ROOT / '.reference' / key
        require(original.git(reference, 'rev-parse', 'HEAD') == commit
                and not original.git(reference, 'status', '--porcelain'),
                'Keep the exact clean historical references')
    for key in ['CC', 'CXX']:
        compiler = Path(os.environ.get(key, ''))
        require(compiler.is_file()
                and compiler.resolve().is_relative_to((ROOT / '.tools/toolchains').resolve()),
                'Activate the locked local compiler before replay')
    expected = specification(profile)
    require(len(expected['fixture_closure']) == (6 if profile == 'modules_native' else 9),
            'Keep the complete original fixture closure')
    evidence.mkdir(parents=True)
    shutil.copyfile(Path(__file__), evidence / 'collector.py')
    report = {'schema': 'teaql.cpp.historical_inherited_business_original.v1',
              'complete': False, 'cpp_commit': original.CPP,
              'runtime_commit': original.RUST, 'generator_commit': original.GENERATOR,
              'collector_sha256': digest(Path(__file__)), 'specification': expected,
              'support_sha256': {name: digest(ROOT / 'tests/migration_8_2_0' / name)
                                 for name in SUPPORT},
              'production_source_sha256': original.expected_sources(),
              'observations': 530, 'adapted_source_only': True,
              'untouched_producer_acceptance': False, 'current_runtime_acceptance': False,
              'whole_stage_complete': False, 'whole_goal_complete': False}
    owned = Path(tempfile.mkdtemp(prefix='teaql_historical_inherited_business_'))
    checkout = owned / 'checkpoint'
    links, adapters, saved_environment = {}, {}, {}
    attached = False
    try:
        report['owned_directory'] = str(owned)
        with (evidence / 'checkout.log').open('w') as output:
            subprocess.run(['git', 'worktree', 'add', '--detach', str(checkout), original.CPP],
                           cwd=ROOT, stdout=output, stderr=subprocess.STDOUT, check=True)
        attached = True
        require(not original.git(checkout, 'status', '--porcelain'),
                'The original checkpoint must start clean')
        require(all(digest(checkout / name) == checksum
                    for name, checksum in original.expected_sources().items()),
                'Keep every original package source and test exact before compilation')
        links[checkout / '.tools'] = ROOT / '.tools'
        (checkout / '.reference').mkdir()
        for name in ['teaql-rs', 'teaql_code_gen']:
            links[checkout / '.reference' / name] = ROOT / '.reference' / name
        for path, destination in links.items():
            path.symlink_to(destination, target_is_directory=True)
        for name in LOCATION_SCRIPTS:
            path = checkout / name
            require(path.read_bytes() == (ROOT / name).read_bytes(),
                    'A location adapter cannot change original validator bytes')
            adapters[name] = (path.read_bytes(), path.stat().st_mode)
            path.unlink()
            path.symlink_to(ROOT / name)
        directory, overrides = audit.install_auditor(owned, checkout)
        changed = {}
        for name in original.git(checkout, 'ls-files').splitlines():
            path, current = checkout / name, ROOT / name
            if path.is_file() and (not current.is_file() or digest(path) != digest(current)):
                changed[name] = {'path': str(path), 'sha256': digest(path)}
        report['original_read_view'] = read_view.install(directory, ROOT, changed)
        report['location_adapter'] = install_location(directory, checkout)
        saved_environment = {key: os.environ.get(key) for key in overrides}
        os.environ.update(overrides)
        report['observer_environment'] = overrides
        report['profile'] = original.execute_frontend(checkout, evidence / profile, expected)
        observed = {}
        for path in sorted(directory.glob('reads_*.json')):
            for name, checksum in strict_json(path.read_text()).items():
                require(digest(Path(name)) == checksum,
                        'An actual historical input changed during execution')
                observed[name] = checksum
        require(observed, 'Record actual original Python input reads')
        report['actual_input_sha256'] = observed
        report['location_records'] = [strict_json(path.read_text())
                                      for path in sorted(directory.glob('inherited_location_*.json'))]
        require(report['location_records'], 'The declared script location adapter must actually execute')
        report['production_sources_unchanged'] = all(digest(checkout / name) == checksum
            for name, checksum in original.expected_sources().items())
        require(report['production_sources_unchanged'], 'The original package sources changed')
        report['complete'] = True
    except BaseException as error:
        report['error'] = str(error)
        raise
    finally:
        for key, value in saved_environment.items():
            if value is None:
                os.environ.pop(key, None)
            else:
                os.environ[key] = value
        for name, (body, mode) in adapters.items():
            path = checkout / name
            require(path.is_symlink() and path.resolve() == (ROOT / name).resolve(),
                    'Preserve an unexpectedly modified location adapter')
            path.unlink()
            path.write_bytes(body)
            path.chmod(mode)
        for path, destination in links.items():
            if path.is_symlink() and path.resolve() == destination.resolve():
                path.unlink()
        references = checkout / '.reference'
        if references.is_dir() and not any(references.iterdir()):
            references.rmdir()
        if attached:
            report['checkpoint_clean'] = not original.git(
                checkout, 'status', '--porcelain', '--untracked-files=all')
            report['nested_repositories_absent'] = not any(
                path != checkout / '.git' for path in checkout.rglob('.git'))
            if report['checkpoint_clean'] and report['nested_repositories_absent']:
                report['owned_source_bytes_removed'] = sum(path.stat().st_size
                    for path in checkout.rglob('*') if path.is_file() and not path.is_symlink())
                subprocess.run(['git', 'worktree', 'remove', str(checkout)], cwd=ROOT, check=True)
        report['worktree_removed'] = not checkout.exists()
        if report['worktree_removed']:
            report['owned_support_bytes_removed'] = sum(path.stat().st_size
                for path in owned.rglob('*') if path.is_file() and not path.is_symlink())
            shutil.rmtree(owned)
        report['owned_directory_removed'] = not owned.exists()
        (evidence / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    require(report['complete'] and report['owned_directory_removed'],
            'Original execution and owned cleanup must both finish')
    print(json.dumps({'profile': profile, 'passed': len(expected['fixture_closure']),
                      'historical_observations': 530, 'current_runtime_acceptance': False}))


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--profile', choices=['native', 'modules_native'], required=True)
    parser.add_argument('--record-directory', type=Path, required=True)
    args = parser.parse_args()
    replay(args.profile, args.record_directory.resolve())


if __name__ == '__main__':
    main()
