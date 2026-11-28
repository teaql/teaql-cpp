"""Reject incomplete or altered original generated-query oracle inputs."""
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import sys

import generated_query_oracle as contract
from run_generator_compiler import BASE, ROOT

ORACLE = BASE / 'm6_query_original_probe_initial_worker.json'
REFERENCE = BASE / 'm6_native_inheritance_initial_worker.json'
SOURCE = ROOT / 'tests/parity/generated_query_adapters_8_2_0_original.rs'


def require(condition, message):
    if not condition:
        raise ValueError(message)


def controls(module, *, oracle_path=ORACLE, reference_path=REFERENCE, source_path=SOURCE,
             count=7, value_field='query', duplicate_id='default'):
    oracle, reference = [json.loads(path.read_bytes()) for path in [oracle_path, reference_path]]
    source = source_path.read_bytes()
    require(len(module.observations(oracle, reference, source)) == count, 'Require the complete valid query corpus')
    rejected = []
    for case in ['schema', 'coerced_complete', 'outcome', 'job_cleanup', 'publication_cleanup', 'model',
                 'mixed_reference', 'changed_reference', 'changed_source', 'configuration', 'native_metadata',
                 'partial_configuration', 'probe_source', 'probe_hash', 'artifact', 'empty_artifacts',
                 'missing_case', 'duplicate_case', 'reordered_cases', 'empty_query', 'extra_observation']:
        invalid = copy.deepcopy(oracle)
        if case == 'schema':
            invalid['schema'] = 'teaql.rust_configuration.job.v1'
        elif case == 'coerced_complete':
            invalid['complete'] = 1
        elif case == 'outcome':
            invalid['outcome'] = 'running'
        elif case == 'job_cleanup':
            invalid['owned_directory_removed'] = False
        elif case == 'publication_cleanup':
            invalid['publication_directory_removed'] = False
        elif case == 'model':
            invalid['model_sha256'] = '0' * 64
        elif case == 'mixed_reference':
            invalid['references_before']['runtime_reference'] = '0' * 40
        elif case == 'changed_reference':
            invalid['references_after']['runtime_reference'] = '0' * 40
        elif case == 'changed_source':
            invalid['original_sources_after']['lib/Cargo.toml'] = '0' * 64
        elif case == 'configuration':
            invalid['configuration'] = []
        elif case == 'native_metadata':
            invalid['native_metadata'] = {}
        elif case == 'partial_configuration':
            invalid['resolution_document']['schema'] = 'teaql.rust_configuration.model_generation.v3'
        elif case == 'probe_source':
            invalid['maintainer_probe']['source'] += '\n'
        elif case == 'probe_hash':
            invalid['maintainer_probe']['source_sha256'] = '0' * 64
        elif case == 'artifact':
            key = next(iter(invalid['maintainer_probe']['artifacts']))
            invalid['maintainer_probe']['artifacts'][key] = '0' * 64
        elif case == 'empty_artifacts':
            for key in ['observer_artifacts', 'configuration_artifacts', 'native_artifacts', 'scalar_artifacts']:
                invalid[key] = {}
            invalid['maintainer_probe']['artifacts'] = {}
        elif case == 'missing_case':
            invalid['maintainer_probe']['observation'].pop()
        elif case == 'duplicate_case':
            invalid['maintainer_probe']['observation'][1]['id'] = duplicate_id
        elif case == 'reordered_cases':
            invalid['maintainer_probe']['observation'].reverse()
        elif case == 'empty_query':
            invalid['maintainer_probe']['observation'][0][value_field] = ''
        elif case == 'extra_observation':
            invalid['maintainer_probe']['observation'][0]['accepted'] = True
        try:
            module.observations(invalid, reference, source)
        except (ValueError, RuntimeError):
            rejected.append(case)
        else:
            raise ValueError('Accepted corrupted original query oracle: ' + case)
    return rejected


def main():
    require(not sys.argv[1:], 'No filtering of the original query controls is allowed')
    spec = importlib.util.spec_from_file_location('imported_generated_query_oracle', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    require(controls(contract) == controls(imported), 'Direct and imported validation differ')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), corruptions_per_module=21,
        direct_and_imported=True, oracle_sha256=hashlib.sha256(ORACLE.read_bytes()).hexdigest())))


if __name__ == '__main__':
    main()
