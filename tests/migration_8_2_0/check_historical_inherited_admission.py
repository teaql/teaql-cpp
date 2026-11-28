"""Reject receipt substitution and routing of current checks through old evidence."""
import argparse
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from unittest.mock import patch

import historical_inherited_business_admission as direct
from historical_query_inputs import ROOT, require, digest


def controls():
    spec = importlib.util.spec_from_file_location('imported_inherited_admission', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    result = {'schema': 'teaql.cpp.historical_inherited_admission_controls.v1',
              'complete': False, 'optimized': bool(sys.flags.optimize),
              'positive_checks': 0, 'refusals': 0, 'cli_admissions': 0, 'cli_refusals': 0,
              'current_runtime_acceptance': False, 'whole_goal_complete': False}

    def reject(action):
        try:
            action()
        except (ValueError, OSError, KeyError, TypeError):
            result['refusals'] += 1
        else:
            raise RuntimeError('Unqualified original evidence or current source guard was admitted')

    with tempfile.TemporaryDirectory(prefix='teaql_inherited_admission_controls_') as temporary:
        owned = Path(temporary)
        for module in [direct, imported]:
            for profile, expected in [('native', 9), ('modules_native', 5)]:
                names = module.selected_names(profile)
                require(len(names) == expected and module.CURRENT_MODULE_GUARD not in names,
                        'Keep current module source ownership out of receipt routes')
                module.validate(profile, names[0])
                result['positive_checks'] += 1
                for selected in ['', 'invented', module.CURRENT_MODULE_GUARD, True, []]:
                    reject(lambda selected=selected: module.validate(profile, selected))
                wrong = 'module_inherited_business_extensions_rust_parity' if profile == 'native' else \
                    'inherited_business_extensions_rust_parity'
                reject(lambda: module.validate(profile, wrong))
            for profile in ['unknown', True, []]:
                reject(lambda profile=profile: module.validate(profile))
            pinned = owned / 'qualification.json'
            original = module.QUALIFICATION
            shutil.copyfile(original, pinned)
            with patch.object(module, 'QUALIFICATION', pinned):
                module.pinned()
                result['positive_checks'] += 1
                raw = pinned.read_bytes()
                pinned.write_bytes(raw + b'\n')
                reject(module.pinned)
                pinned.unlink()
                reject(module.pinned)
                pinned.symlink_to(original)
                reject(module.pinned)
                pinned.unlink()
            for profile in ['native', 'modules_native']:
                mirror = owned / profile
                entry = module.pinned()['profiles'][profile]
                for name in entry['artifact_sha256']:
                    path = mirror / name
                    path.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(ROOT / name, path)
                module.verify_artifacts(profile, mirror)
                result['positive_checks'] += 1
                name = entry['report']
                path = mirror / name
                raw = path.read_bytes()
                for mutation in ['bytes', 'missing', 'symlink']:
                    path.unlink()
                    if mutation == 'bytes':
                        path.write_bytes(raw + b'\nchanged evidence\n')
                    elif mutation == 'symlink':
                        path.symlink_to(ROOT / name)
                    reject(lambda: module.verify_artifacts(profile, mirror))
                    if path.exists() or path.is_symlink():
                        path.unlink()
                    path.write_bytes(raw)
        result['owned_bytes_removed'] = sum(p.stat().st_size for p in owned.rglob('*') if p.is_file())
    base = [sys.executable, '-B'] + (['-O'] if sys.flags.optimize else []) + [str(Path(direct.__file__))]
    for profile, name in [('native', 'inherited_business_extensions_rust_parity'),
                          ('modules_native', 'module_inherited_business_extensions_rust_parity')]:
        for selection, success in [(name, True), (direct.CURRENT_MODULE_GUARD, False)]:
            child = subprocess.run(base + ['--profile', profile, '--check-test', selection],
                                   cwd=ROOT, text=True, capture_output=True)
            require((child.returncode == 0) is success, 'The actual receipt CLI decision differs')
            if success:
                require(json.loads(child.stdout)['current_runtime_acceptance'] is False,
                        'Do not report historical receipt validation as current execution')
                result['cli_admissions'] += 1
            else:
                require('Unknown, current or unexecuted' in child.stderr,
                        'Reject the shared current guard for the intended scope reason')
                result['cli_refusals'] += 1
    result.update(complete=True, owned_directory_removed=not owned.exists(),
                  source_sha256={str(Path(p).relative_to(ROOT)): digest(Path(p)) for p in
                                 [direct.__file__, __file__]})
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--record', type=Path, required=True)
    args = parser.parse_args()
    require(not args.record.exists(), 'Preserve previous admission controls')
    value = controls()
    args.record.write_text(json.dumps(value, indent=2) + '\n')
    print(json.dumps(value))


if __name__ == '__main__':
    main()
