"""Reject incomplete original public/private publication qualification in both import forms."""
import copy
import importlib.util
import json
from pathlib import Path
import sys

import query_publication_oracle as contract
from check_generated_query_oracle import controls, require
from run_generator_compiler import ROOT, BASE


def main():
    require(not sys.argv[1:], 'No filtering of publication oracle admission is allowed')
    spec = importlib.util.spec_from_file_location('imported_publication_oracle', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    oracle_path = BASE / 'm6_publication_original_checked_worker.json'
    source_path = ROOT / 'tests/parity/query_publication_8_2_0_original.rs'
    oracle = json.loads(oracle_path.read_bytes())
    source = source_path.read_bytes()
    rejected = 0
    for module in [contract, imported]:
        controls(module, oracle_path=oracle_path, reference_path=oracle_path,
            source_path=source_path, count=10, value_field='value', duplicate_id='ordinary')
        module.observations(oracle, oracle, source)
        for case in ['missing', 'coerced_pass', 'reordered', 'missing_test', 'source', 'source_hash',
                     'source_member', 'missing_artifact', 'runtime_hash', 'extra_artifact', 'source_manifest']:
            invalid = copy.deepcopy(oracle)
            private = invalid['private_rollup_tests']
            if case == 'missing':
                del invalid['private_rollup_tests']
            elif case == 'coerced_pass':
                private['passed'] = True
            elif case == 'reordered':
                private['names'].reverse()
            elif case == 'missing_test':
                private['names'].pop()
            elif case == 'source':
                private['source'] += '\n'
            elif case == 'source_hash':
                private['source_sha256'] = '0' * 64
            elif case == 'source_member':
                private['source_member'] = 'lib/src/another.rs'
            elif case in ['missing_artifact', 'runtime_hash']:
                runtime = next(iter(set(private['artifacts']) - set(invalid['observer_artifacts'])))
                if case == 'missing_artifact':
                    del private['artifacts'][runtime]
                else:
                    private['artifacts'][runtime] = '0' * 64
            elif case == 'extra_artifact':
                private['artifacts']['/unqualified/extra.rlib'] = '0' * 64
            elif case == 'source_manifest':
                for key in ['original_sources_before', 'original_sources_after']:
                    invalid[key]['lib/src/rollup_support.rs'] = '0' * 64
            try:
                module.observations(invalid, oracle, source)
            except (ValueError, RuntimeError):
                rejected += 1
            else:
                raise ValueError('An altered private helper execution was admitted: ' + case)
    require(rejected == 22, 'Require every private helper corruption in both import forms')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), public_cases=10, private_original_tests=6,
        direct_and_imported=True, shared_corruptions_per_entry=21,
        private_corruptions_per_entry=11)))


if __name__ == '__main__':
    main()
