"""Exercise exact comparison through direct/imported helpers in either Python mode."""
import importlib.util
import json
from pathlib import Path
import sys

import run_checker_metadata_comparison as gate
from run_generator_compiler import load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every metadata comparison control')
    spec = importlib.util.spec_from_file_location('imported_checker_metadata_comparison', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    rejected = 0
    valid = '["{\\"revision\\":\\"source-revision\\"}",true,false]\n'
    for module in [gate, imported]:
        module.require_same(valid, valid)
        for left, right in [(None, valid), (valid, None), ('', ''), (valid.encode(), valid),
                            (valid, valid.encode()), (valid, valid + ' '), (valid, valid.replace('true', '1')),
                            (valid, valid.replace('source-revision', 'altered')),
                            (valid, valid.replace('false', 'true')), (valid, valid.rstrip('\n'))]:
            try:
                module.require_same(left, right)
            except (ValueError, RuntimeError, TypeError):
                rejected += 1
            else:
                raise ValueError('An altered metadata comparison was accepted')
    job.require(rejected == 20, 'Require every direct/imported metadata refusal')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        corruptions_rejected=rejected, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
