"""Exercise importing-epoch admission through normal and imported entry points."""
import copy
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import historical_imported_epoch as direct


def main():
    direct.require(not sys.argv[1:], 'Run every importing-epoch control')
    spec = importlib.util.spec_from_file_location('imported_historical_epoch', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    positives = refusals = removed = cli = 0

    def reject(action):
        nonlocal refusals
        try:
            action()
        except (ValueError, RuntimeError, OSError, KeyError, TypeError):
            refusals += 1
        else:
            raise RuntimeError('Unqualified original importing evidence was admitted')

    for module in (direct, imported):
        with tempfile.TemporaryDirectory(prefix='teaql_imported_epoch_controls_') as temp:
            root = Path(temp)
            assets = (module.FULL, module.NARROW, module.REVIEW)
            for name in assets:
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(module.ROOT / name, path)
            for selected, count in ((None, 158), ('module_document_service_async_rust_parity', 1),
                                    ('module_narrow_integer_codec_rust_parity', 1)):
                result = module.admit(selected, root)
                module.require(result['verified_historical_tests'] == count
                               and result['current_imported_runtime_executed'] is False,
                               'Preserve relocation, source roles and exact scope')
                positives += 1
            for name in ('module_core_collection_contracts', 'context_defaults_rust_parity',
                         'module_unknown_epoch_check', ''):
                reject(lambda name=name: module.admit(name, root))
            for name in assets:
                path = root / name
                original = path.read_bytes()
                path.write_bytes(original + b'\n')
                reject(lambda: module.admit(root=root))
                path.unlink()
                reject(lambda: module.admit(root=root))
                path.symlink_to(module.ROOT / name)
                reject(lambda: module.admit(root=root))
                path.unlink()
                path.write_bytes(original)
            full = module.checked_document(root, module.FULL, module.FULL_SHA256)
            narrow = module.checked_document(root, module.NARROW, module.NARROW_SHA256)
            review = module.checked_document(root, module.REVIEW, module.REVIEW_SHA256)
            for owner, key, value in ((0, 'complete', False), (0, 'inputs_unchanged', False),
                                      (0, 'references_unchanged', False),
                                      (1, 'complete', False), (1, 'imported_after', '0' * 64),
                                      (2, 'complete_additional_importing_source_review', False)):
                values = [copy.deepcopy(full), copy.deepcopy(narrow), copy.deepcopy(review)]
                values[owner][key] = value
                reject(lambda values=values: module.validate_epochs(*values))
            if module is direct:
                flags = ['-B', *(['-O'] if sys.flags.optimize else [])]
                for arguments, expected in (([], 0), (['--check-test', 'module_narrow_integer_codec_rust_parity'], 0),
                                            (['--check-test', 'module_core_collection_contracts'], 1),
                                            (['--emit-cmake'], 0)):
                    command = [sys.executable, *flags, module.__file__, '--root', str(root), *arguments]
                    result = subprocess.run(command, capture_output=True, text=True, timeout=30)
                    module.require(result.returncode == expected, 'Actual importing CLI decision failed')
                    if arguments == ['--emit-cmake']:
                        module.require(result.stdout.startswith('set(teaql_historical_epoch_importing_tests\n')
                                       and result.stdout.count('\n    module_') == 158,
                                       'Emit exactly the historical importing role list')
                    cli += 1
            removed += sum(path.stat().st_size for path in root.rglob('*') if path.is_file())
    direct.require(positives == 6 and refusals == 38 and cli == 4,
                   'Complete every declared direct, imported and CLI decision')
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'positives': positives,
                      'corruptions_rejected': refusals, 'actual_cli_decisions': cli,
                      'owned_bytes_removed': removed}))


if __name__ == '__main__':
    main()
