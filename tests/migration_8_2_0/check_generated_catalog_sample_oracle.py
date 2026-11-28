"""Qualify sealed catalog evidence and the narrowly bounded clock projection."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_catalog_sample_oracle as gate
from run_generator_compiler import ROOT, load_worker


def bootstrap(values):
    return next(event['bootstrap'] for event in values['cases'][0]['audits']
                if event['bootstrap'] is not None)


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every catalog evidence and clock control')
    spec = importlib.util.spec_from_file_location('imported_catalog_sample', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(gate.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/generated_catalog_sample_8_2_0_original.rs').read_bytes()
    kinds = ['complete', 'artifact', 'source', 'model', 'reference', 'configuration',
             'input', 'case', 'order', 'schema_first', 'schema_second', 'before_storage',
             'report', 'generated_count', 'skipped', 'error', 'candidate', 'after_storage',
             'policy', 'audit', 'audit_field', 'bootstrap_actor', 'bootstrap_reason',
             'bootstrap_version', 'bootstrap_time', 'start_time', 'finish_time']
    refused = 0
    clock_refused = 0

    def reject(call, clock=False):
        nonlocal refused, clock_refused
        try:
            call()
        except (ValueError, RuntimeError, TypeError):
            if clock:
                clock_refused += 1
            else:
                refused += 1
        else:
            raise ValueError('Altered catalog evidence was accepted')

    for module in [gate, imported]:
        before = module.canonical(original)
        raw = module.observations(original, original, source)
        normalized = module.comparison(raw)
        for kind in kinds:
            bad = copy.deepcopy(original)
            values = bad['maintainer_probe']['observation']
            row = values['cases'][0]
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'model': bad['model_sha256'] = '0' * 64
            elif kind == 'reference': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'configuration': bad['configuration'] = {}
            elif kind == 'input': values['input'] += '\n'
            elif kind == 'case': values['cases'].pop()
            elif kind == 'order': values['cases'].reverse()
            elif kind == 'schema_first': row['schemaFirst']['ok'] = False
            elif kind == 'schema_second': row['schemaSecond']['ok'] = False
            elif kind == 'before_storage': row['beforeSamples']['status']['rows'].pop()
            elif kind == 'report': row['rounds'][0]['report']['ok'] = False
            elif kind == 'generated_count': row['rounds'][0]['report']['generated']['document'] = 1
            elif kind == 'skipped': row['rounds'][0]['report']['skipped'].append({'changed': True})
            elif kind == 'error': values['cases'][6]['rounds'][0]['report']['error'] += ' changed'
            elif kind == 'candidate': row['candidates']['drafts'].pop()
            elif kind == 'after_storage': row['stored']['entry']['rows'][0]['quantity'] = 99
            elif kind == 'policy': row['plans'][0]['reason'] = 'changed'
            elif kind == 'audit': row['audits'].pop()
            elif kind == 'audit_field': row['audits'][0]['fields'].append({'changed': True})
            elif kind == 'bootstrap_actor': bootstrap(values)['actor'] = 'changed'
            elif kind == 'bootstrap_reason': bootstrap(values)['reason'] = 'changed'
            elif kind == 'bootstrap_version': bootstrap(values)['resultingVersion'] = 99
            elif kind == 'bootstrap_time': bootstrap(values)['occurredAtMillis'] += 1
            elif kind == 'start_time': row['startedAtMillis'] -= 1
            elif kind == 'finish_time': row['finishedAtMillis'] += 1
            job.require(module.canonical(bad) != before, 'Every corruption must change its input')
            reject(lambda: module.observations(bad, bad, source))
        reject(lambda: module.observations(original, original, bytearray(source)))
        reject(lambda: module.observations(original, original, source + b'\n'))
        reference = copy.deepcopy(original)
        reference['configuration'] = {}
        reject(lambda: module.observations(original, reference, source))
        previous = module.CORPUS
        with tempfile.TemporaryDirectory(prefix='teaql_catalog_control_') as directory:
            path = Path(directory) / 'cases.json'
            path.write_bytes(previous.read_bytes() + b'\n')
            try:
                module.CORPUS = path
                reject(lambda: module.observations(original, original, source))
            finally:
                module.CORPUS = previous
        job.require(not Path(directory).exists(), 'Remove owned control inputs')

        shifted = copy.deepcopy(raw)
        for row in shifted['cases']:
            row['startedAtMillis'] += 86400000
            row['finishedAtMillis'] += 86400000
            for event in row['audits']:
                if event['bootstrap'] is not None:
                    event['bootstrap']['occurredAtMillis'] += 86400000
        job.require(module.canonical(module.comparison(shifted)) == module.canonical(normalized),
                    'Project only valid independent real-clock instants')
        for kind in ['start_bool', 'finish_bool', 'start_zero', 'reversed_bounds',
                     'instant_bool', 'instant_before', 'instant_after', 'instant_order', 'bootstrap_extra',
                     'audit_extra', 'case_extra', 'missing_case', 'case_order']:
            bad = copy.deepcopy(raw)
            row = bad['cases'][0]
            if kind == 'start_bool': row['startedAtMillis'] = True
            elif kind == 'finish_bool': row['finishedAtMillis'] = True
            elif kind == 'start_zero': row['startedAtMillis'] = 0
            elif kind == 'reversed_bounds': row['finishedAtMillis'] = row['startedAtMillis'] - 1
            elif kind == 'instant_bool': bootstrap(bad)['occurredAtMillis'] = True
            elif kind == 'instant_before': bootstrap(bad)['occurredAtMillis'] = row['startedAtMillis'] - 1
            elif kind == 'instant_after': bootstrap(bad)['occurredAtMillis'] = row['finishedAtMillis'] + 1
            elif kind == 'instant_order':
                events = [event['bootstrap'] for event in row['audits'] if event['bootstrap'] is not None]
                job.require(len(events) >= 2 and row['startedAtMillis'] < row['finishedAtMillis'],
                            'Require actual distinguishable clock ordering inputs')
                events[0]['occurredAtMillis'] = row['finishedAtMillis']
                events[1]['occurredAtMillis'] = row['startedAtMillis']
            elif kind == 'bootstrap_extra': bootstrap(bad)['extra'] = True
            elif kind == 'audit_extra': row['audits'][0]['extra'] = True
            elif kind == 'case_extra': row['extra'] = True
            elif kind == 'missing_case': bad['cases'].pop()
            elif kind == 'case_order': bad['cases'].reverse()
            reject(lambda: module.comparison(bad), clock=True)
        changed = copy.deepcopy(raw)
        bootstrap(changed)['actor'] = 'changed'
        job.require(module.canonical(module.comparison(changed)) != module.canonical(normalized),
                    'Never project non-clock bootstrap attribution')
        changed = copy.deepcopy(raw)
        changed['cases'][0]['rounds'][0]['report']['generated']['document'] = True
        job.require(module.canonical(module.comparison(changed)) != module.canonical(normalized),
                    'Preserve exact business scalar types')
        job.require(module.canonical(original) == before, 'Preserve every raw original field')
    job.require(refused == 2 * (len(kinds) + 4) and clock_refused == 26,
                'Complete every direct and imported admission control')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_cases=11, corruptions_rejected=refused, clock_corruptions_rejected=clock_refused,
        valid_clock_shift=True, raw_evidence_preserved=True, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
