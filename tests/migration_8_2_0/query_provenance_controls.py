"""Imported corruption controls must remain active under optimized Python."""
import copy
import gzip
import json
import sys
import subprocess
import tempfile
from pathlib import Path
import query_provenance_contract as c
import query_provenance_receipt as receipt


def rejected(callback):
    try:
        callback()
    except (ValueError, TypeError, KeyError):
        return
    raise ValueError('Corrupted query input/observation was admitted')


def main():
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    rows = receipt.guard()
    c.compare(rows, rows)
    count = 0
    for key in rows[0]:
        broken = copy.deepcopy(rows)
        value = broken[0][key]
        broken[0][key] = not value if type(value) is bool else value + 1 if type(value) is int else value + ' altered'
        rejected(lambda: c.compare(broken, rows))
        count += 1
    for key in cases[0]:
        broken = copy.deepcopy(cases)
        broken[0][key] = {'invalid':True}
        rejected(lambda: c.validate_corpus(broken))
        count += 1
    for broken in [rows[:-1], rows + [rows[0]], [], None]:
        rejected(lambda: c.compare(broken, rows))
        count += 1
    for text in ['{"x":1,"x":2}', '{"x":NaN}', '{"x":Infinity}']:
        rejected(lambda: c.strict_json(text))
        count += 1
    report = c.strict_json((c.ORIGINAL / 'report.json').read_text())
    for key in ['exit_code','commands','runtime_commit','source_sha256','observations_sha256',
                'probe_lock_unchanged','original_inputs_unchanged','disposable_outputs_removed']:
        broken = copy.deepcopy(report)
        broken[key] = None
        rejected(lambda: receipt.validate_report(broken))
        count += 1
    with tempfile.TemporaryDirectory(prefix='teaql_query_provenance_controls_') as directory:
        owned = Path(directory)
        marker = owned / 'executed'
        candidate = owned / 'candidate'
        candidate.write_text('#!/bin/sh\ntouch "' + str(marker) + '"\n')
        candidate.chmod(0o700)
        broken = dict(report, exit_code=0, disposable_outputs_removed=False)
        invalid = owned / 'report.json'
        invalid.write_text(json.dumps(broken,indent=2)+'\n')
        command = [sys.executable, *(['-O'] if sys.flags.optimize else []),
                   str(Path(receipt.__file__)), '--reference-report',str(invalid), '--cpp',str(candidate)]
        result = subprocess.run(command,text=True,capture_output=True)
        c.require(result.returncode != 0 and not marker.exists(), 'Invalid receipt started the candidate')
        count += 1
    c.require(not owned.exists(), 'Control outputs survive consumption')
    print(json.dumps({'rejected':count, 'valid_observations':len(rows), 'optimized':bool(sys.flags.optimize)}))


if __name__ == '__main__':
    main()
