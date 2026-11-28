"""Qualify four additive exports without changing any production function body."""
import argparse
import base64
import copy
import gzip
import hashlib
import importlib.util
import json
from pathlib import Path
import sys

from historical_query_inputs import ROOT, BASE, PARENT, PREIMAGES, require, strict_json, digest
from stream_capture_decision_contract import same

PARENT_SHA256 = 'd98db0e5f6f6631898e3a78a4403a1fcbffd3cd0e7e420866806f1fc4e9857a7'
EXPORTS = {
    'teaql_core': {
        'RuntimeSubtypeIdentity': {'kind': 'CXXRecordDecl', 'header': 'teaql_core/include/teaql/core/entity.hpp'},
        'decode_runtime_subtype': {'kind': 'FunctionDecl', 'header': 'teaql_core/include/teaql/core/entity.hpp'}},
    'teaql_sql': {
        'physical_entity_descriptors': {'kind': 'FunctionDecl', 'header': 'teaql_sql/include/teaql/sql/inheritance.hpp'},
        'validate_inherited_storage_columns': {'kind': 'FunctionDecl', 'header': 'teaql_sql/include/teaql/sql/inheritance.hpp'}}}


def original(name):
    require(digest(PARENT) == PARENT_SHA256, 'Preserve the complete preceding Context checkpoint')
    parent = strict_json(PARENT.read_text())
    saved = strict_json(PREIMAGES.read_text())
    require(saved['parent_sha256'] == PARENT_SHA256, 'The captured parent scope changed')
    item = saved['inputs'][name]
    body = gzip.decompress(base64.b64decode(item['gzip_base64'], validate=True))
    require(hashlib.sha256(body).hexdigest() == item['sha256'] ==
            (parent['production_sha256'] | parent['acceptance_sha256'])[name],
            'The exact export predecessor changed: ' + name)
    return body.decode()


def expected_interface(name):
    packages = {package + '/src/lib.cppm': package for package in EXPORTS}
    require(type(name) is str and name in packages, 'Unknown additive module interface')
    package = packages[name]
    before = original(name)
    token = 'export namespace teaql {\n'
    require(token in before, 'The original canonical export namespace is required')
    return before.replace(token, token + ''.join('using ::teaql::' + value + ';\n'
        for value in EXPORTS[package]), 1)


def validate_interface(name, text):
    require(type(text) is str and text == expected_interface(name),
            'Only the four reviewed public using-declarations may be added')


def current_sources():
    parent = strict_json(PARENT.read_text())
    sources = parent['production_sha256'].copy()
    interfaces = {package + '/src/lib.cppm' for package in EXPORTS}
    require(len(sources) == 479 and len(interfaces) == 2, 'Keep the complete production source scope')
    for name, checksum in sources.items():
        if name in interfaces:
            validate_interface(name, (ROOT / name).read_text())
            sources[name] = digest(ROOT / name)
        else:
            require(digest(ROOT / name) == checksum, 'An unrelated production input changed: ' + name)
    return sources


def canonical():
    sources = current_sources()
    before = strict_json(original('docs/module_exports.json'))
    expected = copy.deepcopy(before)
    for package, values in EXPORTS.items():
        require(not set(values).intersection(expected['packages'][package]['teaql']),
                'These public declarations were not exported at the parent checkpoint')
        expected['packages'][package]['teaql'].update(values)
    for name in ['clear_rollup_navigation', 'rollup_navigation_membership']:
        expected['packages']['teaql_core']['teaql::request'][name] = {
            'kind': 'FunctionDecl', 'header': 'teaql_core/include/teaql/core/request.hpp'}
    require(same(strict_json((ROOT / 'docs/module_exports.json').read_text()), expected),
            'Preserve every existing catalog entry and import edge')
    lookups = {'teaql_core_lookup.cpp': list(EXPORTS['teaql_core']),
               'teaql_sql_lookup.cpp': list(EXPORTS['teaql_sql']),
               'lookup.cpp': list(EXPORTS['teaql_core']) + list(EXPORTS['teaql_sql'])}
    for filename, names in lookups.items():
        name = 'modules/tests/' + filename
        after = original(name) + '\nnamespace m3_inheritance_delivery_lookup {\n' + ''.join(
            'using ::teaql::' + value + ';\n' for value in names) + '}\n'
        if filename != 'teaql_sql_lookup.cpp':
            after += ('\nnamespace m1_navigation_alias_lookup {\n'
                      'using ::teaql::request::clear_rollup_navigation;\n'
                      'using ::teaql::request::rollup_navigation_membership;\n}\n')
        require((ROOT / name).read_text() == after, 'Preserve every existing actual import lookup')
    return {'schema': 'teaql.cpp.m3_additive_module_exports.v1', 'parent_sha256': PARENT_SHA256,
        'added_exports': EXPORTS, 'existing_navigation_catalog_repairs': [
            'teaql::request::clear_rollup_navigation', 'teaql::request::rollup_navigation_membership'],
        'production_sha256': sources, 'unchanged_production_inputs': 477,
        'changed_interfaces': {package + '/src/lib.cppm': sources[package + '/src/lib.cppm'] for package in EXPORTS},
        'all_production_function_bodies_preserved': True, 'existing_exports_and_imports_preserved': True,
        'current_module_execution_qualified': False, 'whole_stage_complete': False, 'whole_goal_complete': False}


def validate(value):
    require(type(value) is dict and same(value, canonical()), 'An unqualified module source transition was admitted')
    return value


def controls():
    value = canonical()
    spec = importlib.util.spec_from_file_location('imported_m3_module_export_transition', Path(__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    variants = []
    for key in ['added_exports', 'production_sha256', 'changed_interfaces', 'existing_navigation_catalog_repairs']:
        changed = copy.deepcopy(value)
        changed[key] = {}
        variants.append(changed)
    for key in ['all_production_function_bodies_preserved', 'existing_exports_and_imports_preserved',
                'current_module_execution_qualified', 'whole_stage_complete', 'whole_goal_complete']:
        changed = copy.deepcopy(value)
        changed[key] = not changed[key]
        variants.append(changed)
    changed = copy.deepcopy(value)
    changed['unchanged_production_inputs'] = 479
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
                raise ValueError('A changed source or stage claim was admitted')
        for package in EXPORTS:
            name = package + '/src/lib.cppm'
            text = module.expected_interface(name)
            bad = [text + '\nvoid fabricated_function() {}\n', original(name), '',
                   text.replace('export import ', 'import ', 1)]
            for candidate in bad:
                try:
                    module.validate_interface(name, candidate)
                except ValueError:
                    rejected += 1
                else:
                    raise ValueError('A function or import change was admitted as an additive export')
    return {'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
            'corruptions_rejected': rejected, 'production_function_bodies_preserved': True,
            'runtime_executed': False, 'whole_stage_complete': False}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--controls', action='store_true')
    args = parser.parse_args()
    print(json.dumps(controls() if args.controls else canonical(), indent=2))
