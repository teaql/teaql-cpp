"""Reject changed generated findings and passive artifacts in either Python mode."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_checker_presentation_oracle as gate
from run_generator_compiler import ROOT, BASE, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every generated presentation control')
    spec = importlib.util.spec_from_file_location('imported_generated_checker_presentation', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(gate.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/generated_checker_presentation_8_2_0_original.rs').read_bytes()
    artifact = (BASE / 'm6_checker_factories_cpp/teaql/checker-model.json').read_bytes()
    refusals = 0

    def reject(call):
        nonlocal refusals
        try:
            call()
        except (ValueError, RuntimeError, TypeError):
            refusals += 1
        else:
            raise ValueError('An altered generated presentation input was accepted')

    kinds = ['complete', 'artifact_identity', 'probe_source', 'reference', 'model', 'input',
             'case', 'case_order', 'case_id', 'before', 'after', 'human', 'debug', 'wire',
             'wire_type', 'retained', 'retained_order', 'retained_finding', 'schema']
    artifact_document = job.strict_json(artifact)
    for module in [gate, imported]:
        before = module.canonical(original)
        module.observations(original, original, source)
        module.require_artifact(artifact)
        job.require(module.warning_lines('CHECKER_MESSAGE_FIRST\nnoise\nCHECKER_MESSAGE_SECOND\n') ==
                    ['CHECKER_MESSAGE_FIRST', 'CHECKER_MESSAGE_SECOND'],
                    'Keep each warning in its actual stream order')
        for invalid in [None, b'CHECKER_MESSAGE_FIRST', [], False, 1]:
            reject(lambda: module.warning_lines(invalid))
        for kind in kinds:
            bad = copy.deepcopy(original)
            observation = bad['maintainer_probe']['observation']
            row = observation['cases'][0]
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'artifact_identity': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'probe_source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'reference': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'model': bad['model_sha256'] = '0' * 64
            elif kind == 'input': observation['input'] += '\n'
            elif kind == 'case': observation['cases'].pop()
            elif kind == 'case_order': observation['cases'].reverse()
            elif kind == 'case_id': row['id'] += '/changed'
            elif kind == 'before': row['before'].pop()
            elif kind == 'after': row['afterDrop'].pop()
            elif kind == 'human': row['before'][0]['human'] += ' changed'
            elif kind == 'debug': row['before'][0]['debug'] += ' changed'
            elif kind == 'wire': row['before'][0]['wire'].pop()
            elif kind == 'wire_type': row['before'][0]['wire'][0] = 1
            elif kind == 'retained': observation['retained'].pop()
            elif kind == 'retained_order': observation['retained'].reverse()
            elif kind == 'retained_finding': observation['retained'][0]['findings'][0]['human'] += ' changed'
            elif kind == 'schema': bad['schema'] += '/changed'
            reject(lambda: module.observations(bad, bad, source))
        reject(lambda: module.observations(original, original, bytearray(source)))
        reject(lambda: module.observations(original, original, source + b'\n'))
        altered_reference = copy.deepcopy(original)
        altered_reference['configuration'] = {}
        reject(lambda: module.observations(original, altered_reference, source))
        previous = module.CORPUS
        with tempfile.TemporaryDirectory(prefix='teaql_checker_factory_controls_') as directory:
            path = Path(directory) / 'cases.json'
            path.write_bytes(previous.read_bytes() + b'\n')
            try:
                module.CORPUS = path
                reject(lambda: module.observations(original, original, source))
            finally:
                module.CORPUS = previous
        job.require(not Path(directory).exists(), 'Remove owned input copies')
        changed_revision = copy.deepcopy(artifact_document)
        changed_revision['revision'] = 'altered'
        changed_entities = copy.deepcopy(artifact_document)
        changed_entities['entities'] = {}
        for bad in [None, bytearray(artifact), b'', artifact + b'\n',
                    json.dumps(changed_revision).encode(), json.dumps(changed_entities).encode()]:
            reject(lambda: module.require_artifact(bad))
        job.require(before == module.canonical(original), 'Controls must not mutate accepted evidence')
        module.observations(original, original, source)
        module.require_artifact(artifact)
    job.require(refusals == 68, 'Require every direct/imported generated presentation refusal')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_scenes=32, corruptions_rejected=refusals, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
