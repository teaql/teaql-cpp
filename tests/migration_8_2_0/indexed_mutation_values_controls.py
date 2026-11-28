"""Direct and imported validation controls, including optimized Python."""
import argparse
import copy
import gzip
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import indexed_mutation_values_inputs as inputs
import indexed_mutation_values_contract as c


def rejects(action):
    try:
        action()
    except (ValueError, TypeError, KeyError, OSError):
        return
    raise ValueError('A corrupt acceptance input was admitted')


def run_controls():
    corpus = inputs.strict_json(inputs.CORPUS.read_text())
    cases = inputs.validate_corpus(corpus)
    original = inputs.strict_json((c.ORIGINAL / 'report.json').read_text())
    observations = c.validate_original(original, c.ORIGINAL, cases)
    c.compare(observations, observations, cases)
    counts = {'corpus': 0, 'observations': 0, 'receipts': 0, 'cli_before_candidate': 0}
    for name in ['schema', 'runtime_commit', 'cases', 'unknown', 'bool_capacity', 'order', 'operation', 'duplicate']:
        bad = copy.deepcopy(corpus)
        if name in ['schema', 'runtime_commit']:
            bad[name] = 'wrong'
        elif name == 'cases':
            bad['cases'].pop()
        elif name == 'unknown':
            bad['unknown'] = True
        elif name == 'bool_capacity':
            bad['cases'][0]['capacity'] = True
        elif name == 'order':
            bad['cases'].reverse()
        elif name == 'operation':
            bad['cases'][0]['actions'].pop()
        else:
            bad['cases'].append(copy.deepcopy(bad['cases'][0]))
        rejects(lambda: inputs.validate_corpus(bad))
        counts['corpus'] += 1
    for name in ['missing_case', 'order', 'missing_step', 'debug', 'pretty', 'entry', 'field',
                 'outcome', 'layout', 'bool_length', 'empty', 'unknown', 'nan_equality']:
        bad = copy.deepcopy(observations)
        step = bad[0]['steps'][0]
        if name == 'missing_case':
            bad.pop()
        elif name == 'order':
            bad.reverse()
        elif name == 'missing_step':
            bad[0]['steps'].pop()
        elif name in ['debug', 'pretty']:
            step[name] += ' normalized'
        elif name in ['entry', 'field']:
            step['entries' if name == 'entry' else 'fields'][0][0] = 'wrong'
        elif name == 'outcome':
            step['outcome'] = {'value': 'invented'}
        elif name == 'layout':
            step['layout'] = 1
        elif name == 'bool_length':
            step['len'] = True
        elif name == 'empty':
            step['empty'] = True
        elif name == 'unknown':
            step['unknown'] = True
        else:
            bad[6]['steps'][6]['outcome']['value']['equal'] = True
        rejects(lambda: c.compare(bad, observations, cases))
        counts['observations'] += 1
    for name in ['status', 'exit_code', 'runtime_commit', 'corpus_sha256', 'inputs_sha256',
                 'runner_sha256', 'fixture_sha256', 'source_sha256', 'commands', 'case_count',
                 'step_count', 'sources_unchanged', 'probe_lock_unchanged', 'owned_directory_removed',
                 'whole_stage_complete', 'artifacts', 'binary_sha256', 'rustc_sha256', 'unknown']:
        bad = copy.deepcopy(original)
        bad[name] = None
        rejects(lambda: c.validate_original(bad, c.ORIGINAL, cases))
        counts['receipts'] += 1
    rejects(lambda: inputs.strict_json('{"a":1,"a":2}'))
    rejects(lambda: inputs.strict_json('{"a":NaN}'))
    with tempfile.TemporaryDirectory(prefix='teaql_indexed_mutation_values_controls_') as temporary:
        directory = Path(temporary)
        marker = directory / 'executed'
        program = directory / 'candidate'
        program.write_text('#!' + sys.executable + '\nfrom pathlib import Path\nPath(' + repr(str(marker)) + ').touch()\n')
        program.chmod(0o700)
        for option in ['--corpus', '--expected']:
            supplied = directory / 'forged.json'
            supplied.write_text('{}')
            command = [sys.executable, '-B', str(Path(c.__file__)), '--cpp', str(program), option, str(supplied)]
            result = subprocess.run(command, text=True, capture_output=True)
            inputs.require(result.returncode != 0 and not marker.exists(), 'Corrupt input must reject before launching the candidate')
            counts['cli_before_candidate'] += 1
    return {'schema': 'teaql.cpp.indexed_mutation_values_controls.v1', 'status': 'passed',
            'optimized': bool(sys.flags.optimize), 'python_optimize': os.environ.get('PYTHONOPTIMIZE'),
            'controls': counts, 'whole_stage_complete': False}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--record', type=Path)
    args = parser.parse_args()
    result = run_controls()
    if args.record:
        args.record.parent.mkdir(parents=True, exist_ok=True)
        args.record.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result))


if __name__ == '__main__':
    main()
