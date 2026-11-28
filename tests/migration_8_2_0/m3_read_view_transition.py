"""Verify the exact handwritten observer boundary adaptation and unchanged expectations."""
import argparse
import base64
import gzip
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from historical_query_inputs import ROOT, BASE, require, strict_json, digest

PROBE = 'tests/parity/joined_inheritance_8_2_0_probe.cpp'
REPLACEMENTS = [
    ('Json describe(Memory memory, const EntityDescriptor& entity) {\n',
     'Json describe(Memory memory, const EntityDescriptor& entity) {\n    const auto& descriptor = entity.read();\n'),
    ('detail::model_put(output, "name", entity.name);', 'detail::model_put(output, "name", descriptor.name);'),
    ('detail::model_put(output, "table", entity.table_name);', 'detail::model_put(output, "table", descriptor.table_name);'),
    ('detail::model_put(output, "root", entity.inheritance_root().name);',
     'detail::model_put(output, "root", entity.inheritance_root().read().name);'),
    ('for (const auto& property : entity.properties)', 'for (const auto& property : descriptor.properties)'),
    ('for (const auto& relation : entity.relations)', 'for (const auto& relation : descriptor.relations)'),
    ('for (const auto& child : entity.inheritance_children)', 'for (const auto& child : descriptor.inheritance_children)'),
]


def validate_source(before, after):
    require(type(before) is bytes and type(after) is bytes, 'Exact observer source bytes are required')
    expected = before.decode()
    for old, new in REPLACEMENTS:
        require(expected.count(old) == 1, 'The original observer boundary is not unique')
        expected = expected.replace(old, new, 1)
    require(after == expected.encode(), 'Observer changes exceed the declared immutable read-view boundary')


def sources():
    freeze = strict_json((BASE / 'context_id_source_freeze.json').read_text())
    captured = strict_json((BASE / 'historical_query_parent_inputs.json').read_text())['inputs'][PROBE]
    before = gzip.decompress(base64.b64decode(captured['gzip_base64'], validate=True))
    require(hashlib.sha256(before).hexdigest() == captured['sha256'] == freeze['acceptance_sha256'][PROBE],
            'The exact frozen original observer source is required')
    after = (ROOT / PROBE).read_bytes()
    validate_source(before, after)
    unchanged = ['tests/parity/joined_inheritance_8_2_0_original.rs',
                 'tests/parity/joined_inheritance_corpus_8_2_0.json',
                 'tests/migration_8_2_0/joined_inheritance_contract.py',
                 'tests/migration_8_2_0/compare_joined_inheritance.py']
    require(all(digest(ROOT / name) == freeze['acceptance_sha256'][name] for name in unchanged),
            'The original Rust observer, expected input matrix or comparison changed')
    require(all(digest(ROOT / name) == checksum for name, checksum in freeze['production_sha256'].items()),
            'The observer adaptation must not change production functions')
    return before, after, unchanged


def controls(before, after):
    spec = importlib.util.spec_from_file_location('imported_m3_read_view_transition', Path(__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    variants = [after + b'\n// extra behavior\n', before,
        after.replace(b'const auto& descriptor = entity.read();', b'auto descriptor = entity.read();'),
        after.replace(b'"name", descriptor.name', b'"name", descriptor.table_name'),
        after.replace(b'"root", entity.inheritance_root().read().name', b'"root", descriptor.name'),
        after.replace(b'for (const auto& relation : descriptor.relations)', b'for (const auto& relation : descriptor.properties)'),
        after.replace(b'"Binary"', b'"Unknown"'), after[:-1]]
    count = 0
    for module in [sys.modules[__name__], imported]:
        module.validate_source(before, after)
        for value in variants:
            try:
                module.validate_source(before, value)
            except ValueError:
                count += 1
            else:
                raise ValueError('Undeclared observer behavior or value normalization was accepted')
    return count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--controls', action='store_true')
    args = parser.parse_args()
    before, after, unchanged = sources()
    report = {'exact_read_view_adaptation': True, 'source_boundaries': len(REPLACEMENTS),
        'before_sha256': hashlib.sha256(before).hexdigest(), 'after_sha256': hashlib.sha256(after).hexdigest(),
        'unchanged_reference_and_contract_files': unchanged, 'production_functions_unchanged': True,
        'new_compatibility_exception': False, 'whole_stage_complete': False, 'whole_goal_complete': False}
    if args.controls:
        report['direct_and_imported_corruptions_rejected'] = controls(before, after)
        report['optimized'] = bool(sys.flags.optimize)
    print(json.dumps(report))


if __name__ == '__main__':
    main()
