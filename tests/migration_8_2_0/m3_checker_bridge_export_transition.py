"""Extend the exact M3 export repair with the existing Checker vocabulary bridge."""
import argparse
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import sys

import m3_module_export_transition as parent
from historical_query_inputs import ROOT, PARENT, require, strict_json, digest
from stream_capture_decision_contract import same

BRIDGE = 'canonical_field_from_storage'
RUNTIME_INTERFACE = 'teaql_runtime/src/lib.cppm'


def expected_interface(name):
    if name == RUNTIME_INTERFACE:
        token = 'export namespace teaql::detail {\n'
        before = parent.original(name)
        require(token in before, 'The existing internal runtime protocol namespace is required')
        return before.replace(token, token + 'using ::teaql::detail::' + BRIDGE + ';\n', 1)
    return parent.expected_interface(name)


def validate_interface(name, text):
    require(type(name) is str and name in {RUNTIME_INTERFACE, 'teaql_core/src/lib.cppm', 'teaql_sql/src/lib.cppm'}
            and type(text) is str and text == expected_interface(name),
            'Only the five existing declarations may be added to their facades')


def current_sources():
    require(digest(PARENT) == parent.PARENT_SHA256, 'Preserve the complete Context source checkpoint')
    sources = strict_json(PARENT.read_text())['production_sha256'].copy()
    interfaces = {RUNTIME_INTERFACE, 'teaql_core/src/lib.cppm', 'teaql_sql/src/lib.cppm'}
    require(len(sources) == 479, 'Keep the complete current production inventory')
    for name, checksum in sources.items():
        if name in interfaces:
            validate_interface(name, (ROOT / name).read_text())
            sources[name] = digest(ROOT / name)
        else:
            require(digest(ROOT / name) == checksum, 'An unrelated production source changed: ' + name)
    return sources


def canonical():
    sources = current_sources()
    catalog = strict_json(parent.original('docs/module_exports.json'))
    for package, values in parent.EXPORTS.items():
        catalog['packages'][package]['teaql'].update(values)
    for name in ['clear_rollup_navigation', 'rollup_navigation_membership']:
        catalog['packages']['teaql_core']['teaql::request'][name] = {
            'kind': 'FunctionDecl', 'header': 'teaql_core/include/teaql/core/request.hpp'}
    catalog['packages']['teaql_runtime']['teaql::detail'][BRIDGE] = {
        'kind': 'FunctionDecl', 'header': 'teaql_runtime/include/teaql/runtime/detail/ledger_keys.hpp'}
    require(same(strict_json((ROOT / 'docs/module_exports.json').read_text()), catalog),
            'Preserve the exact catalog, namespace responsibilities and import graph')
    inheritance = {'teaql_core_lookup.cpp': list(parent.EXPORTS['teaql_core']),
        'teaql_sql_lookup.cpp': list(parent.EXPORTS['teaql_sql']),
        'lookup.cpp': list(parent.EXPORTS['teaql_core']) + list(parent.EXPORTS['teaql_sql']),
        'teaql_runtime_lookup.cpp': []}
    for filename, names in inheritance.items():
        name = 'modules/tests/' + filename
        expected = parent.original(name)
        if names:
            expected += '\nnamespace m3_inheritance_delivery_lookup {\n' + ''.join(
                'using ::teaql::' + value + ';\n' for value in names) + '}\n'
        if filename in {'lookup.cpp', 'teaql_core_lookup.cpp'}:
            expected += ('\nnamespace m1_navigation_alias_lookup {\n'
                'using ::teaql::request::clear_rollup_navigation;\n'
                'using ::teaql::request::rollup_navigation_membership;\n}\n')
        if filename in {'lookup.cpp', 'teaql_runtime_lookup.cpp'}:
            expected += '\nnamespace m3_checker_bridge_lookup {\nusing ::teaql::detail::' + BRIDGE + ';\n}\n'
        require((ROOT / name).read_text() == expected, 'Preserve the complete actual import lookups')
    return {'schema': 'teaql.cpp.m3_checker_bridge_module_exports.v1',
        'parent_context_sha256': parent.PARENT_SHA256, 'four_public_exports': parent.EXPORTS,
        'existing_internal_checker_bridge': 'teaql::detail::' + BRIDGE,
        'production_sha256': sources, 'unchanged_production_inputs': 476,
        'all_production_function_bodies_preserved': True, 'all_header_declarations_preserved': True,
        'existing_exports_and_imports_preserved': True, 'current_module_execution_qualified': False,
        'whole_stage_complete': False, 'whole_goal_complete': False}


def validate(value):
    require(type(value) is dict and same(value, canonical()), 'Unqualified Checker bridge export transition')
    return value


def controls():
    value = canonical()
    spec = importlib.util.spec_from_file_location('imported_checker_bridge_export_transition', Path(__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    variants = []
    for key in ['four_public_exports', 'production_sha256', 'existing_internal_checker_bridge']:
        changed = copy.deepcopy(value)
        changed[key] = {}
        variants.append(changed)
    for key in ['all_production_function_bodies_preserved', 'all_header_declarations_preserved',
                'existing_exports_and_imports_preserved', 'current_module_execution_qualified',
                'whole_stage_complete', 'whole_goal_complete']:
        changed = copy.deepcopy(value)
        changed[key] = not changed[key]
        variants.append(changed)
    rejected = 0
    for module in [sys.modules[__name__], imported]:
        module.validate(value)
        for candidate in variants:
            try:
                module.validate(candidate)
            except ValueError:
                rejected += 1
            else:
                raise ValueError('A weakened Checker bridge transition was admitted')
        for name in [RUNTIME_INTERFACE, 'teaql_core/src/lib.cppm', 'teaql_sql/src/lib.cppm']:
            text = module.expected_interface(name)
            for candidate in [text + '\nvoid invented() {}\n', parent.original(name), '']:
                try:
                    module.validate_interface(name, candidate)
                except ValueError:
                    rejected += 1
                else:
                    raise ValueError('A function change or missing export was admitted')
    return {'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
            'corruptions_rejected': rejected, 'production_function_bodies_preserved': True,
            'runtime_executed': False, 'whole_stage_complete': False}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--controls', action='store_true')
    args = parser.parse_args()
    print(json.dumps(controls() if args.controls else canonical(), indent=2))
