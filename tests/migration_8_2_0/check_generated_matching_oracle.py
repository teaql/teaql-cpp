"""Exercise complete matching and generated-interface oracle admission in both forms."""
import importlib.util
import json
from pathlib import Path
import sys
from types import SimpleNamespace

import generated_matching_oracle as matching
from check_generated_query_oracle import controls, require
from run_generator_compiler import ROOT, BASE


def main():
    require(not sys.argv[1:], 'No filtering of matching admission controls is allowed')
    spec = importlib.util.spec_from_file_location('imported_generated_matching_oracle', Path(matching.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    counts = []
    for module in [matching, imported]:
        for count, observe in [(18, module.observations), (5, module.generated_observations)]:
            rejected = controls(SimpleNamespace(observations=observe),
                oracle_path=BASE / 'm6_matching_original_checked_worker.json',
                source_path=ROOT / 'tests/parity/generated_matching_8_2_0_original.rs',
                count=count, value_field='value', duplicate_id='absent')
            require(len(rejected) == 21, 'Require every shared binding/corpus corruption')
            counts.append(len(rejected))
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), complete_original_cases=18,
        generated_interface_cases=5, corruptions_per_entry=21, direct_and_imported=True,
        full_and_generated_entrypoints_checked=True)))


if __name__ == '__main__':
    main()
