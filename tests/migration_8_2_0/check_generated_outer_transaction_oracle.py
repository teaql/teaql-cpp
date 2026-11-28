"""Exercise complete transaction evidence through direct/imported optimized-safe gates."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_outer_transaction_oracle as gate
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every outer-transaction admission control')
    spec = importlib.util.spec_from_file_location('imported_generated_outer_transaction', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(gate.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/generated_outer_transaction_8_2_0_original.rs').read_bytes()
    kinds = ['complete', 'artifact', 'source', 'model', 'reference', 'input', 'case', 'case_order',
             'case_id', 'outcome', 'inside', 'context', 'early_audit', 'pending_before',
             'pending_after', 'pending_version', 'stored_before_retry', 'stored', 'audit',
             'policy_order', 'checks', 'resolutions', 'fix_evidence', 'retry_type', 'committed_cause']
    refused = 0

    def reject(call):
        nonlocal refused
        try:
            call()
        except (ValueError, RuntimeError, TypeError):
            refused += 1
        else:
            raise ValueError('Altered transaction evidence was accepted')

    for module in [gate, imported]:
        before = module.canonical(original)
        module.observations(original, original, source)
        for kind in kinds:
            bad = copy.deepcopy(original)
            values = bad['maintainer_probe']['observation']
            first = values['cases'][0]
            rollback = next(row for row in values['cases'] if row['id'] == 'rollback/explicit_retry')
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'model': bad['model_sha256'] = '0' * 64
            elif kind == 'reference': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'input': values['input'] += '\n'
            elif kind == 'case': values['cases'].pop()
            elif kind == 'case_order': values['cases'].reverse()
            elif kind == 'case_id': first['id'] += '/changed'
            elif kind == 'outcome': first['outcome']['ok'] = 1
            elif kind == 'inside': first['inside'] = []
            elif kind == 'context': first['inside'][0]['contextSame'] = False
            elif kind == 'early_audit': first['inside'][0]['auditCount'] = 1
            elif kind == 'pending_before': first['pendingBefore']['empty'] = True
            elif kind == 'pending_after': rollback['pendingAfter']['changes'].pop()
            elif kind == 'pending_version': rollback['pendingAfter']['changes'][0]['originalVersion'] = 99
            elif kind == 'stored_before_retry': rollback['storedBeforeRetry']['documents'][0][2] = 'changed'
            elif kind == 'stored': first['stored']['entries'][0][3] = 99
            elif kind == 'audit': first['audits'].pop()
            elif kind == 'policy_order': first['plans'][0]['operations'].reverse()
            elif kind == 'checks': first['checks'].append('changed')
            elif kind == 'resolutions': first['resolutions'].pop()
            elif kind == 'fix_evidence': first['fixEvidence'].pop()
            elif kind == 'retry_type': rollback['retry']['ok'] = 1
            elif kind == 'committed_cause':
                next(row for row in values['cases'] if row['id'] == 'committed/audit_failure')['outcome']['error']['cause'] = None
            job.require(module.canonical(bad) != module.canonical(original),
                        'A corruption control must actually change its input')
            reject(lambda: module.observations(bad, bad, source))
        reject(lambda: module.observations(original, original, bytearray(source)))
        reject(lambda: module.observations(original, original, source + b'\n'))
        reference = copy.deepcopy(original)
        reference['configuration'] = {}
        reject(lambda: module.observations(original, reference, source))
        previous = module.CORPUS
        with tempfile.TemporaryDirectory(prefix='teaql_outer_transaction_control_') as directory:
            path = Path(directory) / 'cases.json'
            path.write_bytes(previous.read_bytes() + b'\n')
            try:
                module.CORPUS = path
                reject(lambda: module.observations(original, original, source))
            finally:
                module.CORPUS = previous
        job.require(not Path(directory).exists(), 'Remove every owned input copy')
        module.observations(original, original, source)
        job.require(module.canonical(original) == before, 'Do not mutate admitted original evidence')
    job.require(refused == 58, 'Complete all direct/imported transaction refusals')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_cases=11, corruptions_rejected=refused, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
