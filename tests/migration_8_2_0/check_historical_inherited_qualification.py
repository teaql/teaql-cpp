"""Check exact two-frontend sealing and refuse incomplete or destructive inputs."""
import argparse
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import qualify_historical_inherited_business as direct
from historical_query_inputs import ROOT, BASE, require, digest


def controls():
    spec = importlib.util.spec_from_file_location('imported_inherited_qualification', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    directories = {'native': BASE / 'm7_historical_inherited_original_native_isolated',
                   'modules_native': BASE / 'm7_historical_inherited_original_modules'}
    qualified = BASE / 'm7_historical_inherited_original_qualification.json'
    result = {'schema': 'teaql.cpp.historical_inherited_qualification_controls.v1',
              'complete': False, 'optimized': bool(sys.flags.optimize), 'positives': 0,
              'refusals': 0, 'cli_admissions': 0, 'cli_refusals': 0,
              'current_runtime_acceptance': False, 'whole_goal_complete': False}

    def reject(action):
        try:
            action()
        except (ValueError, OSError, KeyError, TypeError):
            result['refusals'] += 1
        else:
            raise RuntimeError('An incomplete original qualification or output replacement was admitted')

    with tempfile.TemporaryDirectory(prefix='teaql_inherited_qualification_controls_') as temporary:
        owned = Path(temporary)
        for index, module in enumerate([direct, imported]):
            output = owned / ('valid_' + str(index) + '.json')
            module.qualify(directories, output)
            require(output.read_bytes() == qualified.read_bytes(), 'Reproduce the exact qualified bytes')
            result['positives'] += 1
            reject(lambda: module.qualify(directories, output))
            require(output.read_bytes() == qualified.read_bytes(), 'Preserve existing qualification bytes')
            for variant in [{}, {'native': directories['native']},
                            dict(directories, unexpected=directories['native']),
                            {'native': directories['modules_native'], 'modules_native': directories['native']},
                            dict(directories, native=owned / 'missing_evidence')]:
                missing = owned / ('invalid_' + str(index) + '.json')
                reject(lambda variant=variant: module.qualify(variant, missing))
                require(not missing.exists(), 'An invalid seal must not publish partial output')
            reject(lambda: module.qualify(directories, owned / 'missing_parent/result.json'))
            alias = owned / ('alias_' + str(index))
            alias.symlink_to(qualified)
            reject(lambda: module.qualify(directories, alias))
            alias.unlink()
        command = [sys.executable, '-B'] + (['-O'] if sys.flags.optimize else []) + [
            str(Path(direct.__file__)), '--native-evidence', str(directories['native']),
            '--module-evidence', str(directories['modules_native'])]
        output = owned / 'cli_qualification.json'
        for success in [True, False]:
            child = subprocess.run(command + ['--output', str(output)], cwd=ROOT,
                                   capture_output=True, text=True)
            require((child.returncode == 0) is success, 'The real sealing CLI decision differs')
            require(output.read_bytes() == qualified.read_bytes(), 'The CLI preserves complete original evidence')
            if success:
                require(json.loads(child.stdout)['current_runtime_acceptance'] is False,
                        'Sealing old execution cannot qualify current runtime behavior')
                result['cli_admissions'] += 1
            else:
                require('Preserve previous qualifications' in child.stderr, 'Refuse for the intended output reason')
                result['cli_refusals'] += 1
        result['owned_bytes_removed'] = sum(p.stat().st_size for p in owned.rglob('*') if p.is_file())
    result.update(complete=True, owned_directory_removed=not owned.exists(),
                  source_sha256={str(Path(p).relative_to(ROOT)): digest(Path(p))
                                 for p in [direct.__file__, __file__]})
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--record', type=Path, required=True)
    args = parser.parse_args()
    require(not args.record.exists(), 'Preserve the previous complete sealing controls')
    value = controls()
    args.record.write_text(json.dumps(value, indent=2) + '\n')
    print(json.dumps(value))


if __name__ == '__main__':
    main()
