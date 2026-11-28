"""Check complete request state admission through direct and imported validators."""
import importlib.util
import json
from pathlib import Path
import sys
from types import SimpleNamespace
import copy

import generated_request_state_oracle as contract
from check_generated_query_oracle import controls, require
from run_generator_compiler import ROOT, BASE


def main():
    require(not sys.argv[1:], 'No filtering of request state admission controls is allowed')
    spec = importlib.util.spec_from_file_location('imported_request_state_oracle', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    arguments = dict(oracle_path=BASE / 'm6_request_state_original_initial_worker.json',
        source_path=ROOT / 'tests/parity/generated_request_state_8_2_0_original.rs',
        count=20, value_field='value')
    method_rejections = 0
    for module in [contract, imported]:
        for observe in [module.observations, module.cpp_observations]:
            require(len(controls(SimpleNamespace(observations=observe), **arguments)) == 21,
                    'Require every direct/imported full request state corruption')
        oracle, reference = [json.loads(path.read_bytes()) for path in [arguments['oracle_path'],
            BASE / 'm6_native_inheritance_initial_worker.json']]
        source = arguments['source_path'].read_bytes()
        module.cpp_observations(oracle, reference, source)
        for case in module.NATIVE_METHODS:
            invalid = copy.deepcopy(oracle)
            value = next(value for value in invalid['maintainer_probe']['observation'] if value['id'] == case)
            rust, cpp, count = module.NATIVE_METHODS[case]
            value['value'] = value['value'].replace('method: Some("' + rust + '")',
                                                  'method: Some("' + cpp + '")', 1)
            try:
                module.cpp_observations(invalid, reference, source)
            except (ValueError, RuntimeError):
                method_rejections += 1
            else:
                raise ValueError('Accepted an unqualified original native method spelling')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), complete_original_cases=20,
        corruptions_per_entry=21, direct_and_imported=True,
        raw_and_cpp_entries_checked=True, native_method_corruptions_rejected=method_rejections)))


if __name__ == '__main__':
    main()
