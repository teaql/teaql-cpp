"""Keep compiler-fixture replay distinct from a fresh formal generation job."""
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import sys

import replay_cpp_generation as replay

ROOT = Path(__file__).resolve().parents[2]
REFERENCE = ROOT / 'measurements/migration/2026_11_23_rust_8_2_0/m6_native_relations_initial.json'
SHA256 = 'f8912b0bc5f1964b4c9bee5339374411d361af814355b1a9316851a2009e580b'


def require(value, message):
    if not value:
        raise ValueError(message)


def controls(module):
    parent_bytes = REFERENCE.read_bytes()
    require(hashlib.sha256(parent_bytes).hexdigest() == SHA256, 'Preserve the complete original probe')
    parent = json.loads(parent_bytes)
    worker_bytes = Path(parent['worker_receipt']).read_bytes()
    worker = json.loads(worker_bytes)
    model = (ROOT / 'tests/generator/relations.xml').read_bytes()
    module.reference_inputs(parent_bytes, worker_bytes, SHA256, model)
    rejected = []
    for name in ['parent_seal', 'worker_seal', 'model', 'parent_complete', 'parent_cleanup',
                 'worker_complete', 'worker_outcome', 'worker_cleanup', 'publication_cleanup',
                 'mixed_pair', 'changed_reference', 'changed_source', 'metadata_schema', 'compiler_lock']:
        changed_parent, changed_worker = copy.deepcopy(parent), copy.deepcopy(worker)
        actual_model = model
        if name == 'parent_complete':
            changed_parent['complete'] = 1
        elif name == 'parent_cleanup':
            changed_parent['owned_directory_removed'] = False
        elif name == 'worker_complete':
            changed_worker['complete'] = 1
        elif name == 'worker_outcome':
            changed_worker['outcome'] = 'job_failure'
        elif name == 'worker_cleanup':
            changed_worker['owned_directory_removed'] = False
        elif name == 'publication_cleanup':
            changed_worker['publication_directory_removed'] = False
        elif name == 'mixed_pair':
            changed_worker['references_before']['runtime_reference'] = 'fe82a18982415f1746df9a2cf7c42f5e9abdc6d3'
            changed_worker['references_after'] = copy.deepcopy(changed_worker['references_before'])
        elif name == 'changed_reference':
            changed_worker['references_after']['runtime_reference'] = '0' * 40
        elif name == 'changed_source':
            changed_worker['original_sources_after']['lib/Cargo.toml'] = '0' * 64
        elif name == 'metadata_schema':
            changed_worker['resolution_document']['schema'] = 'teaql.rust_configuration.model_generation.v3'
        elif name == 'compiler_lock':
            changed_parent['toolchain']['target'] = 'mips-unknown-linux-musl'
        elif name == 'model':
            actual_model += b'\n'
        data = json.dumps(changed_worker).encode()
        changed_parent['worker_receipt_sha256'] = hashlib.sha256(data).hexdigest()
        if name == 'worker_seal':
            changed_parent['worker_receipt_sha256'] = '0' * 64
        document = json.dumps(changed_parent).encode()
        seal = hashlib.sha256(document).hexdigest()
        if name == 'parent_seal':
            seal = '0' * 64
        try:
            module.reference_inputs(document, data, seal, actual_model)
        except (ValueError, RuntimeError):
            rejected.append(name)
        else:
            raise ValueError('Accepted corrupt compiler-fixture replay: ' + name)
    return rejected


def main():
    require(not sys.argv[1:], 'The complete replay controls take no selection arguments')
    spec = importlib.util.spec_from_file_location('imported_cpp_emitter_replay', Path(replay.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    results = [controls(module) for module in [replay, imported]]
    require(results[0] == results[1], 'Direct and imported validation must reject the same changes')
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
        'corruptions_rejected_per_module': len(results[0]), 'fresh_original_compilation_claimed': False}))


if __name__ == '__main__':
    main()
