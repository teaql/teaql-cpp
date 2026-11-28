"""Imported corruption controls for complete typed observations and source receipts."""
import copy
import json
from pathlib import Path
import tempfile
import finalized_consumers_contract as gate

c = gate.c


def rejected(callback):
    try:
        callback()
    except ValueError:
        return
    raise ValueError('A corrupted finalized-consumer input was accepted')


def main():
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    expected = gate.original()
    accepted = gate.cpp_expectations(expected)
    gate.compare(copy.deepcopy(accepted), expected)
    invalid_inputs = [None, {}, [], cases[:-1], copy.deepcopy(cases), copy.deepcopy(cases)]
    invalid_inputs[-2][0]['indexed'] = 0
    invalid_inputs[-1][0]['unexpected'] = True
    for value in invalid_inputs:
        rejected(lambda value=value: c.validate_corpus(value))
    rejected(lambda: c.strict_json('{"id":0,"id":1}'))
    rejected(lambda: c.strict_json('{"value":NaN}'))
    mutations = []

    def changed(index, key, value):
        rows = copy.deepcopy(accepted)
        rows[index][key] = value
        mutations.append(rows)

    changed(0, 'id', False)
    changed(0, 'debug', expected[0]['debug'] + ' ')
    changed(0, 'pretty', expected[0]['pretty'] + '\n')
    changed(0, 'bound', 1)
    changed(0, 'fixes', False)
    changed(0, 'checks', expected[0]['checks'] + 1)
    changed(0, 'finalized', expected[0]['finalized'] + 1)
    changed(0, 'finalized_bound', not expected[0]['finalized_bound'])
    changed(0, 'panic', 'an invented diagnostic')
    changed(0, 'results', [{'rule': 'Required', 'path': 'wrong', 'message': None}])
    changed(120, 'bound', not expected[120]['bound'])
    changed(120, 'debug', expected[120]['debug'].replace('reviewed', 'later'))
    changed(120, 'unexpected', True)
    changed(20, 'debug', expected[20]['debug'])
    changed(20, 'bound', False)
    changed(20, 'panic', 'a changed customer failure')
    mutations.extend([accepted[:-1], accepted + [accepted[-1]], copy.deepcopy(expected)])
    for index, rows in enumerate(mutations):
        c.require(json.dumps(rows, sort_keys=True) != json.dumps(accepted, sort_keys=True),
                  'Control must change its observation: ' + str(index))
        rejected(lambda rows=rows: gate.compare(rows, expected))
    report = c.strict_json((gate.ORIGINAL / 'report.json').read_text())
    receipt_controls = 0
    with tempfile.TemporaryDirectory(prefix='teaql_finalized_consumers_controls_') as temporary:
        directory = Path(temporary)
        for key, value in [('status', 'failed'), ('runtime_commit', 'wrong'),
                           ('sources_unchanged', False), ('case_count', 143)]:
            modified = copy.deepcopy(report)
            modified[key] = value
            (directory / 'report.json').write_text(json.dumps(modified))
            rejected(lambda: gate.original(directory))
            receipt_controls += 1
    c.require(not directory.exists(), 'Owned control output cleanup failed')
    print(json.dumps({'status': 'passed', 'input_controls': len(invalid_inputs) + 2,
                      'observation_controls': len(mutations), 'receipt_controls': receipt_controls}))


if __name__ == '__main__':
    main()
