"""Qualify the combined lower-layer lookup without changing any facade or function."""
import argparse
import copy
import gzip
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from historical_query_inputs import ROOT, BASE, require, digest
from m3_checker_bridge_export_transition import current_sources

CPP = ROOT / 'modules/tests/lookup.cpp'
CHECKER = ROOT / 'scripts/verify_module_exports.py'
BEFORE_CPP = BASE / 'm5_lookup_core_only_before.cpp.gz'
BEFORE_CHECKER = BASE / 'm5_lookup_core_only_before.py.gz'
CPP_SHA = '84375482479f2a707199d83ab13cda26d8de090535c9328d1cca6e1dd2a2b234'
CHECKER_SHA = '5c5d4095c2d01cd334e30fc047ace8c88459bc99b07d41653ba3c97fd33f8bce'


def imported_checker():
    spec = importlib.util.spec_from_file_location('imported_module_exports_lookup_guard', CHECKER)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def original(path, checksum):
    import hashlib
    value = gzip.decompress(path.read_bytes())
    require(hashlib.sha256(value).hexdigest() == checksum, 'Preserve the exact failed lookup/checker source')
    return value.decode()


def expected_checker():
    text = original(BEFORE_CHECKER, CHECKER_SHA)
    helper = '''def validate_combined_lookup(text, expected):
    if names(text) != expected:
        raise ValueError("Combined lookup must contain exactly the Memory/Async/Core exports")
    if re.findall(r"^import (\\w+);", text, re.M) != ["teaql_memory", "teaql_async", "teaql_core"]:
        raise ValueError("Combined lookup must retain its three lower-layer imports")


'''
    text = text.replace('def main():\n', helper + 'def main():\n', 1)
    addition = '''    combined = {namespace + "::" + name
                for package in ["teaql_memory", "teaql_async", "teaql_core"]
                for namespace, declarations in ledger["packages"][package].items()
                for name in declarations}
    validate_combined_lookup(lookup, combined)
'''
    marker = '    if re.search(r"^#include [<\\\"]teaql/", lookup, re.M):\n'
    require(marker in text, 'Keep the original header-free lookup guard')
    text = text.replace(marker, addition + marker, 1)
    return text.replace('if __name__ == "__main__":\n    main()\n',
        'if __name__ == "__main__":\n    import argparse\n'
        '    argparse.ArgumentParser(description=__doc__).parse_args()\n    main()\n')


def validate_checker(text):
    require(type(text) is str and text == expected_checker(),
            'Only the additive lower-layer and CLI preflight checks may change')


def canonical():
    before = original(BEFORE_CPP, CPP_SHA)
    after = before.replace('using ::teaql::physical_entity_descriptors;\n', '')
    after = after.replace('using ::teaql::validate_inherited_storage_columns;\n', '')
    after = after.replace('\nnamespace m3_checker_bridge_lookup {\nusing ::teaql::detail::canonical_field_from_storage;\n}\n', '')
    require(CPP.read_text() == after, 'Only the three out-of-scope combined aliases may be removed')
    validate_checker(CHECKER.read_text())
    ledger = json.loads((ROOT / 'docs/module_exports.json').read_text())
    allowed = {namespace + '::' + name
        for package in ['teaql_memory', 'teaql_async', 'teaql_core']
        for namespace, declarations in ledger['packages'][package].items() for name in declarations}
    module = imported_checker()
    module.validate_combined_lookup(after, allowed)
    for package, declarations in [('teaql_sql', ['physical_entity_descriptors', 'validate_inherited_storage_columns']),
                                   ('teaql_runtime', ['detail::canonical_field_from_storage'])]:
        lookup = (ROOT / 'modules/tests' / (package + '_lookup.cpp')).read_text()
        require(all('using ::teaql::' + name + ';' in lookup for name in declarations),
                'Keep every owning-package isolated lookup')
    return {'schema': 'teaql.cpp.m5_lower_layer_lookup_transition.v1',
        'production_sha256': current_sources(), 'lookup_sha256': digest(CPP),
        'checker_sha256': digest(CHECKER), 'all_facades_unchanged': True,
        'all_production_functions_unchanged': True, 'owning_isolated_lookups_retained': True,
        'combined_imports': ['teaql_memory', 'teaql_async', 'teaql_core'],
        'whole_stage_complete': False, 'whole_goal_complete': False}


def controls():
    canonical()
    ledger = json.loads((ROOT / 'docs/module_exports.json').read_text())
    allowed = {namespace + '::' + name
        for package in ['teaql_memory', 'teaql_async', 'teaql_core']
        for namespace, declarations in ledger['packages'][package].items() for name in declarations}
    text = CPP.read_text()
    variants = [
        original(BEFORE_CPP, CPP_SHA),
        text + '\nusing ::teaql::physical_entity_descriptors;\n',
        text + '\nusing ::teaql::detail::canonical_field_from_storage;\n',
        text.replace('using ::teaql::RuntimeSubtypeIdentity;\n', ''),
        text.replace('import teaql_core;\n', ''),
        text + '\nimport teaql_sql;\n',
        text.replace('import teaql_async;\n', 'import teaql_runtime;\n'),
    ]
    rejected = 0
    for module in [imported_checker(), imported_checker()]:
        module.validate_combined_lookup(text, allowed)
        for candidate in variants:
            try:
                module.validate_combined_lookup(candidate, allowed)
            except ValueError:
                rejected += 1
            else:
                raise ValueError('A wrong-layer or incomplete lookup was admitted')
    for candidate in [original(BEFORE_CHECKER, CHECKER_SHA),
                      expected_checker().replace('if names(text) != expected:', 'if False:'),
                      expected_checker().replace('    validate_combined_lookup(lookup, combined)\n', '')]:
        try:
            validate_checker(candidate)
        except ValueError:
            rejected += 1
        else:
            raise ValueError('A weakened active checker source was admitted')
    direct_rejections = 0
    with tempfile.TemporaryDirectory(prefix='teaql_m5_lookup_guard_controls_') as temporary:
        owned = Path(temporary)
        files = {'scripts/verify_module_exports.py', 'docs/module_exports.json',
                 'modules/tests/lookup.cpp'}
        for package, namespaces in ledger['packages'].items():
            files.update({package + '/src/lib.cppm', 'modules/tests/' + package + '_lookup.cpp'})
            files.update(value['header'] for declarations in namespaces.values() for value in declarations.values())
        for name in files:
            destination = owned / name
            require(destination.resolve().is_relative_to(owned), 'Every copied control input must stay owned')
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / name, destination)
        command = [sys.executable, '-B'] + (['-O'] if sys.flags.optimize else []) + [str(owned / 'scripts/verify_module_exports.py')]
        def execute():
            return subprocess.run(command, text=True, capture_output=True, timeout=15)
        positive = execute()
        require(positive.returncode == 0, 'The exact copied active checker must pass')
        for candidate in variants:
            (owned / 'modules/tests/lookup.cpp').write_text(candidate)
            require(execute().returncode != 0, 'An actual corrupt lookup file passed the active CLI')
            direct_rejections += 1
        (owned / 'modules/tests/lookup.cpp').write_text(text)
        invalid = subprocess.run(command + ['--invented'], text=True, capture_output=True, timeout=15)
        require(invalid.returncode != 0 and invalid.stdout == '', 'Unknown CLI must reject before qualification')
        direct_rejections += 1
    require(not owned.exists(), 'Remove the complete owned control tree')
    return {'optimized': bool(sys.flags.optimize), 'imported_validations': True,
        'scope_and_source_corruptions_rejected': rejected, 'actual_cli_corruptions_rejected': direct_rejections,
        'owned_control_tree_removed': True, 'production_functions_unchanged': True,
        'whole_stage_complete': False}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--controls', action='store_true')
    args = parser.parse_args()
    print(json.dumps(controls() if args.controls else canonical(), indent=2))
