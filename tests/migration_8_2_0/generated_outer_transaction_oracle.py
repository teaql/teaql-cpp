"""Admit complete generated graph transactions and retained pending-ledger observations."""
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_outer_transaction_original_worker.json'
ORIGINAL_SHA256 = '3bcdcf99ab077bf9f0a6eac82a6ca063ee00d4c2457d869d81158aca0aea4664'
CORPUS = ROOT / 'tests/parity/generated_outer_transaction_corpus_8_2_0.json'
CORPUS_SHA256 = 'ea2b654d53f7006457ea5100bbb0285a237490c0dcee6500e690a436d054ee50'


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete transaction compiler records and exact source bytes')
    values = validate_binding(oracle, reference, source)['observation']
    original = ORIGINAL.read_bytes()
    job.require(job.sha(original) == ORIGINAL_SHA256
                and canonical(oracle) == canonical(job.strict_json(original)),
                'Keep the complete unchanged original outer-transaction execution')
    corpus = CORPUS.read_bytes()
    job.require(job.sha(corpus) == CORPUS_SHA256, 'Keep all original transaction cases')
    fixtures = job.strict_json(corpus)
    job.require(fixtures['schema'] == 'teaql.cpp.generated_outer_transaction_cases.v1'
                and len(fixtures['cases']) == 11, 'Require every ordinary/Send and failure case')
    job.require(type(values) is dict and set(values) == {'input', 'cases'}
                and values['input'] == corpus.decode('utf-8') and type(values['cases']) is list
                and [row['id'] for row in values['cases']] == [row['id'] for row in fixtures['cases']],
                'Retain the complete exact transaction corpus and ordered results')
    fields = {'id', 'outcome', 'checks', 'resolutions', 'plans', 'audits', 'fixEvidence', 'stored',
              'inside', 'pendingBefore', 'pendingAfter', 'storedBeforeRetry', 'auditCountBeforeRetry',
              'retry', 'pendingAfterRetry'}
    for row in values['cases']:
        job.require(type(row) is dict and set(row) == fields
            and type(row['inside']) is list and len(row['inside']) == 1
            and set(row['inside'][0]) == {'contextSame', 'result', 'pending', 'auditCount'}
            and row['inside'][0]['contextSame'] is True
            and type(row['inside'][0]['auditCount']) is int and row['inside'][0]['auditCount'] == 0,
            'Keep complete scoped save results and deferred audit observations')
        for snapshot in [row['pendingBefore'], row['pendingAfter'], row['pendingAfterRetry'],
                         row['inside'][0]['pending']]:
            job.require(type(snapshot) is dict and set(snapshot) == {'present', 'empty', 'changes'}
                and type(snapshot['present']) is bool and type(snapshot['empty']) is bool
                and type(snapshot['changes']) is list and all(type(change) is dict
                    and set(change) == {'entity', 'id', 'originalVersion', 'values'}
                    and type(change['values']) is dict for change in snapshot['changes']),
                'Keep every typed pending field, identity and original version')
    return values
