"""Exercise domain-workspace input refusals without compiling or executing C++."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import console_graph_check as graph
import run_domain_console_workspace as console
from run_generator_compiler import load_worker


def replace_integer(value, replacement):
    if type(value) is dict:
        for key, child in value.items():
            if type(child) is int:
                value[key] = replacement(child)
                return True
            if replace_integer(child, replacement):
                return True
    elif type(value) is list:
        for index, child in enumerate(value):
            if type(child) is int:
                value[index] = replacement(child)
                return True
            if replace_integer(child, replacement):
                return True
    return False


def corrupt_both_observations(value):
    graph.require(replace_integer(value['actual']['cases'], lambda number: number + 1),
                  'Require an observed integer')
    value['expected'] = copy.deepcopy(value['actual'])


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for name in ['generation', 'workspace', 'library-generation', 'library', 'baseline', 'receipt']:
        parser.add_argument('--' + name, type=Path, required=True)
    args = parser.parse_args()
    for name, value in vars(args).items():
        setattr(args, name, value.resolve())
    graph.require(not args.receipt.exists() and args.receipt.parent.is_dir(),
                  'Preserve preceding input-control evidence')
    job = load_worker()
    record = dict(schema='teaql.cpp.m6_domain_console_input_controls.v1', complete=False,
        optimized=not __debug__, driver_sha256=job.sha(Path(console.__file__).read_bytes()),
        checker_sha256=job.sha(Path(graph.__file__).read_bytes()),
        controls_source=Path(__file__).read_text(), steps=[], whole_goal_complete=False)

    def imported(arguments, refusal=None):
        try:
            console.read_inputs(arguments)
        except Exception as error:
            graph.require(refusal is not None and refusal in str(error),
                          'Unexpected imported validation error: ' + str(error))
            return str(error)
        graph.require(refusal is None, 'Imported validation accepted invalid input')
        return 'accepted'

    with tempfile.TemporaryDirectory(prefix='teaql_domain_console_controls_') as directory:
        owned = Path(directory)
        inputs = copy.copy(args)
        inputs.receipt = owned / 'unused_acceptance.json'
        inputs.validate_only = True

        def exercise(label, arguments, refusal=None):
            message = imported(arguments, refusal)
            argv = [sys.executable, *(['-O'] if not __debug__ else []), '-B', console.__file__]
            for name in ['generation', 'workspace', 'library_generation', 'library', 'baseline', 'receipt']:
                argv.extend(['--' + name.replace('_', '-'), str(getattr(arguments, name))])
            argv.append('--validate-only')
            result = subprocess.run(argv, capture_output=True, text=True, timeout=180, check=False)
            graph.require((result.returncode == 0) if refusal is None else
                (result.returncode != 0 and refusal in result.stdout + result.stderr),
                'CLI validation returned the wrong result: ' + label + result.stderr)
            record['steps'].append(dict(label=label, imported=message, command=argv,
                exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr))

        exercise('valid_complete_inputs', inputs)
        baseline = graph.strict_json(args.baseline.read_bytes())
        for label, mutation, refusal in [
            ('incomplete_baseline', lambda value: value.update(complete=False), 'Bind the exact current runtime'),
            ('missing_runtime_owner', lambda value: value['production_sha256'].pop(
                next(iter(value['production_sha256']))), 'Bind the exact current runtime'),
            ('missing_observation', lambda value: value['actual']['cases'].pop(), 'Require every graph observation'),
            ('missing_graph_detail', lambda value: value['actual']['cases'][0].pop('stored'),
                'Retain complete outcomes'),
            ('stale_probe_source', lambda value: value.update(source_sha256='0' * 64),
                'Bind the exact current runtime'),
            ('rewritten_actual_and_expected', corrupt_both_observations,
                'Complete graph observations differ')]:
            changed = copy.deepcopy(baseline)
            mutation(changed)
            path = owned / (label + '.json')
            path.write_text(json.dumps(changed, allow_nan=False))
            invalid = copy.copy(inputs)
            invalid.baseline = path
            exercise(label, invalid, refusal)

        for label, replacement in [('integer_to_bool', lambda value: bool(value)),
                                   ('integer_to_float', lambda value: float(value))]:
            changed = copy.deepcopy(baseline['actual'])
            graph.require(replace_integer(changed['cases'], replacement), 'Require an observed integer')
            try:
                graph.compare_observations(changed, baseline['actual'], console.CORPUS.read_text())
            except ValueError as error:
                graph.require('Complete graph observations differ' in str(error), 'Unexpected scalar refusal')
                record['steps'].append(dict(label=label, imported=str(error)))
            else:
                raise ValueError('Scalar type corruption was accepted: ' + label)
        for text in ['{"duplicate":1,"duplicate":2}', '{"number":NaN}']:
            try:
                graph.strict_json(text)
            except ValueError as error:
                record['steps'].append(dict(label='strict_json_refusal', input=text, imported=str(error)))
            else:
                raise ValueError('Malformed JSON was accepted')
        graph.require(not inputs.receipt.exists(), 'Validation unexpectedly created execution evidence')
        record['complete'] = True
    record['owned_directory_removed'] = not owned.exists()
    args.receipt.write_text(json.dumps(record, indent=2) + '\n')
    print(json.dumps(dict(complete=True, optimized=record['optimized'], checks=len(record['steps']))))


if __name__ == '__main__':
    main()
