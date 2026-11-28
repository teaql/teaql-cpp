"""Qualify current MIR parsing against the retained, unchanged original compile."""
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import sys

import rust_configuration_protocol_8_2_0 as protocol

ROOT = Path(__file__).resolve().parents[2]
RECEIPT = ROOT / 'measurements/migration/2026_11_23_rust_8_2_0/m6_current_relations_initial_worker.json'
RECEIPT_SHA256 = '8a63d66b72b42662861f4f3eee5a4333906f4a798f1acf966d8c456732ebe815'
EXPECTED = [
    ('Platform', 'profile', 'option', 'profile::entity::Profile'),
    ('Platform', 'school_list', 'list', 'school::entity::School'),
    ('Platform', 'device_list', 'list', 'device::entity::Device'),
    ('School', 'platform', 'option', 'platform::entity::Platform'),
    ('Profile', 'platform', 'option', 'platform::entity::Platform'),
    ('Device', 'platform', 'option', 'platform::entity::Platform'),
]


def inputs(data):
    protocol.require(hashlib.sha256(data).hexdigest() == RECEIPT_SHA256,
                     'Keep the unchanged original compile and failed collector receipt')
    record = json.loads(data)
    protocol.require(record['complete'] is False and record['outcome'] == 'job_failure'
        and record['owned_directory_removed'] and record['publication_directory_removed'],
        'This parser replay must not relabel the failed complete collector')
    protocol.require(hashlib.sha256(record['mir'].encode()).hexdigest() == record['mir_sha256'],
                     'Keep the exact compiled MIR')
    descriptors = json.loads(next(row['stdout'] for row in record['steps']
                                  if row['label'] == 'original_descriptors'))
    owners = {row['module']: row['owner'] for row in descriptors}
    original = Path(record['owned_directory']) / 'original/lib/src'
    sources = {row['module'] + '::entity': {
        'path': str(original / row['module'] / 'entity.rs'),
        'owner': owners[row['module']], 'getter_methods': row['getter_methods'],
    } for row in record['original_inventory']['entities']}
    return record['mir'], sources


def validate(mir, sources, parser=protocol):
    result = parser.projection_facts(mir, sources)
    parser.verify_membership(result, EXPECTED, [])
    parser.require(result['relation_call_count'] == 9 and len(result['other_relation_calls']) == 3,
                   'Keep the complete original relation-call inventory')
    parser.require(result['runtime_commit'] == 'ebbc6c3ef3f241e4f35f4db997944fe31853cc51'
        and result['generator_commit'] == '2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7',
        'Keep the authentic current reference pair')
    return result


def controls(parser):
    mir, sources = inputs(RECEIPT.read_bytes())
    result = validate(mir, sources, parser)
    projection = next(row for row in result['projections'] if row['relation'] == 'school_list')
    getter = result['other_relation_calls'][0]
    call, getter_call = projection['call'], getter['call']
    call_local = parser.LOCAL.fullmatch(parser.CALL.fullmatch('    ' + call)[4].split(', ')[3])[1]
    edits = {
        'header': mir.replace('WARNING', 'UNKNOWN', 1),
        'old_json_method': mir.replace('::borrowed_json_values::', '::borrowed_json::'),
        'unknown_json_method': mir.replace('::borrowed_json_values::', '::unknown::'),
        'unknown_closure': mir.replace('::borrowed_json_values::{closure#0}', '::borrowed_json_values::{closure#1}'),
        'call_syntax': mir.replace(call, call.replace('resolve_relation_list', 'resolve_relation_unknown'), 1),
        'missing_projection': mir.replace(call, '', 1),
        'duplicate_projection': mir.replace(call, call + '\n' + call, 1),
        'wrong_type': mir.replace(call, call.replace('school::entity::School', 'device::entity::Device'), 1),
        'wrong_cardinality': mir.replace(call, call.replace('resolve_relation_list', 'resolve_relation_option'), 1),
        'clobbered_constant': mir.replace(call, call_local + ' = const ();\n' + call, 1),
        'dead_constant': mir.replace(call, 'StorageDead(' + call_local + ');\n' + call, 1),
        'cross_block_constant': mir.replace(call, 'bb999999: {\n' + call, 1),
        'unknown_getter': mir.replace(getter['function'], getter['function'].replace('::platform(', '::unknown('), 1),
        'old_getter_closure': mir.replace(getter['function'], getter['function'].replace('::platform(', '::platform::{closure#0}('), 1),
        'missing_getter': mir.replace(getter_call, '', 1),
        'duplicate_getter': mir.replace(getter_call, getter_call + '\n' + getter_call, 1),
        'getter_cardinality': mir.replace(getter_call, getter_call.replace('resolve_relation_option', 'resolve_relation_list'), 1),
    }
    for name, line_number, value in [('wrong_owner', projection['owner_constant_line'], 'WrongOwner'),
                                    ('empty_relation', projection['relation_constant_line'], '')]:
        lines = mir.splitlines(keepends=True)
        line = lines[line_number - 1]
        lines[line_number - 1] = line[:line.index('= const ')] + '= const ' + json.dumps(value) + ';\n'
        edits[name] = ''.join(lines)
    rejected = []
    for name, changed in edits.items():
        parser.require(changed != mir, 'A corruption control must actually change the input: ' + name)
        try:
            validate(changed, sources, parser)
        except parser.ProtocolError:
            rejected.append(name)
        else:
            raise parser.ProtocolError('Accepted corrupted current MIR: ' + name)
    for name in ['source_path', 'owner_identity', 'getter_inventory', 'missing_module']:
        changed = copy.deepcopy(sources)
        if name == 'source_path':
            changed['school::entity']['path'] += '.wrong'
        elif name == 'owner_identity':
            changed['school::entity']['owner'] = 'WrongOwner'
        elif name == 'getter_inventory':
            changed['school::entity']['getter_methods'].append('absent')
        else:
            changed.pop('school::entity')
        try:
            validate(mir, changed, parser)
        except parser.ProtocolError:
            rejected.append(name)
        else:
            raise parser.ProtocolError('Accepted corrupted source inventory: ' + name)
    return rejected


def main():
    protocol.require(not sys.argv[1:], 'The complete current protocol selection takes no arguments')
    spec = importlib.util.spec_from_file_location('imported_current_projection_protocol', Path(protocol.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    rejected = [controls(module) for module in [protocol, imported]]
    for data in [RECEIPT.read_bytes() + b'\n', b'{}']:
        try:
            inputs(data)
        except protocol.ProtocolError:
            pass
        else:
            raise protocol.ProtocolError('Accept no altered original receipt')
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'exact_current_projections': 6,
        'complete_relation_calls': 9, 'direct_and_imported': True,
        'mir_corruptions_rejected_per_module': len(rejected[0]),
        'receipt_corruptions_rejected': 2, 'original_failed_collector_relabelled': False}))


if __name__ == '__main__':
    main()
