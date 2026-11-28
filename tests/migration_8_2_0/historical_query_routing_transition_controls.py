"""Verify exact dispatcher-only edits and imported registration corruption controls."""
import base64
import gzip
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import sys

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
import historical_query_active_routing as routing

COMMANDS = ['add_executable', 'add_test', 'target_link_libraries', 'target_include_directories',
    'target_compile_definitions', 'target_compile_options', 'target_compile_features',
    'target_link_options', 'target_sources', 'add_dependencies']


def validate_source_contract_transition(text, predecessor):
    anchor = '    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/source_contracts_8_2_0.cmake '
    require(predecessor.count(anchor) == 1, 'Keep the exact active-output transition anchor')
    addition = '''    if(TEAQL_HISTORICAL_QUERY_ROUTING)
        # Keep the original producer and frozen manifest unchanged. All changes
        # belong to the explicitly checked active registration output.
        string(REPLACE "add_test(" "teaql_query_add_test("
            teaql_active_source_contracts "${teaql_active_source_contracts}")
    endif()
'''
    require(text == predecessor.replace(anchor, addition + anchor, 1),
            'Only the active registration output may use the query dispatcher')


def original(entry):
    import hashlib
    value = gzip.decompress(base64.b64decode(entry['gzip_base64'], validate=True))
    require(hashlib.sha256(value).hexdigest() == entry['sha256'], 'Preserve exact CMake/guard predecessors')
    return value.decode()


def validate_transitions():
    before = strict_json((BASE / 'historical_query_dispatcher_preimages.json').read_text())
    pattern = r'(?m)^(\s*)teaql_query_(' + '|'.join(COMMANDS) + r')\('
    counts = {}
    for name in ['tests/CMakeLists.txt', 'modules/CMakeLists.txt']:
        restored, count = re.subn(pattern, lambda m: m[1] + m[2] + '(', (ROOT / name).read_text())
        require(restored == original(before[name]), 'Every target, source, argument and fixture body must remain: ' + name)
        counts[name] = count
    root = original(before['CMakeLists.txt'])
    expected = root.replace('include(cmake/historical_mutation_values.cmake)\n',
        'include(cmake/historical_mutation_values.cmake)\ninclude(cmake/historical_query.cmake)\n')
    require((ROOT / 'CMakeLists.txt').read_text() == expected, 'Only the explicit dispatcher include may be added')
    validate_source_contract_transition((ROOT / 'modules/source_contracts.cmake').read_text(),
        original(before['modules/source_contracts.cmake']))
    old_hooks = strict_json((BASE / 'historical_query_preceding_guard_hook_preimages.json').read_text())
    hook = '''    if any(row.get('name') == 'historical_5_0_6_query_checkpoint' for row in document.get('tests', [])):
        from historical_query_active_routing import restore_parent_inventory as restore_query_parent
        document = restore_query_parent(document, build, profile)
'''
    for name, value in old_hooks.items():
        text = original(value)
        declaration = next(line + '\n' for line in text.splitlines() if line.startswith('def validate_registration('))
        require((ROOT / name).read_text() == text.replace(declaration, declaration + hook, 1),
                'Keep every preceding validation body and immutable table: ' + name)
    presets = json.loads(gzip.decompress((BASE / 'historical_query_supported_presets_before.json.gz').read_bytes()))
    next(p for p in presets['configurePresets'] if p['name'] == 'native')['cacheVariables']['TEAQL_HISTORICAL_QUERY_ROUTING'] = 'ON'
    next(p for p in presets['configurePresets'] if p['name'] == 'sanitize')['cacheVariables']['TEAQL_HISTORICAL_QUERY_ROUTING'] = 'OFF'
    next(p for p in presets['buildPresets'] if p['name'] == 'modules_native')['jobs'] = 1
    require(presets == strict_json((ROOT / 'CMakePresets.json').read_text()),
            'Only qualified native routing and serial module scheduling may change in presets')
    return counts


def main():
    require(not sys.argv[1:], 'The complete transition control has no selection arguments')
    counts = validate_transitions()
    spec = importlib.util.spec_from_file_location('imported_active_query_registration', Path(routing.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    transition_spec = importlib.util.spec_from_file_location('imported_query_transition', Path(__file__))
    imported_transition = importlib.util.module_from_spec(transition_spec)
    transition_spec.loader.exec_module(imported_transition)
    source_before = strict_json((BASE / 'historical_query_dispatcher_preimages.json').read_text())
    predecessor = original(source_before['modules/source_contracts.cmake'])
    source = (ROOT / 'modules/source_contracts.cmake').read_text()
    source_rejected = 0
    for module in [sys.modules[__name__], imported_transition]:
        module.validate_source_contract_transition(source, predecessor)
        for changed, old in [(source + '# altered output\n', predecessor),
                (source.replace('teaql_query_add_test(', 'add_test('), predecessor),
                (source.replace('TEAQL_HISTORICAL_QUERY_ROUTING', 'TRUE'), predecessor),
                (source, predecessor.replace('source_contracts_8_2_0.cmake', 'other.cmake'))]:
            try:
                module.validate_source_contract_transition(changed, old)
            except ValueError:
                source_rejected += 1
            else:
                raise ValueError('Reject changes outside the exact active source-contract transition')
    results = {}
    for profile in ['native', 'modules_native']:
        build = ROOT / ('build_native_current' if profile == 'native' else 'build_modules_native')
        document = strict_json(subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'], text=True))
        for module in [routing, imported]:
            module.validate_registration(document, build, profile)
            rejected = module.controls(document, build, profile)
            view = module.restore_parent_inventory(document, build, profile)
            require(module.SETUP not in {row['name'] for row in view['tests']},
                    'The qualified parent view must not recursively reapply new routing')
            results.setdefault(profile, 0)
            results[profile] += rejected
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
        'exact_dispatcher_callsites': counts, 'registration_corruptions_rejected': results,
        'source_contract_corruptions_rejected': source_rejected,
        'preceding_guard_bodies_preserved': True, 'runtime_function_changes': False}))


if __name__ == '__main__':
    main()
