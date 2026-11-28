"""Bind independent original execution before comparison or imported controls."""
import argparse
import copy
import gzip
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import rollup_navigation_contract as c

REPORT_SHA256 = '39eb377298303c427c47ab968b01b2e5745ad00d97f01d3d1aa166be950fa489'


def validate_report(record):
    c.require(hashlib.sha256((json.dumps(record,indent=2)+'\n').encode()).hexdigest()==REPORT_SHA256,
              'Original navigation execution receipt differs')


def original(report_path=c.ORIGINAL/'report.json', expected=c.ORIGINAL/'observations.json.gz'):
    c.require(c.digest(report_path)==REPORT_SHA256, 'Original navigation receipt bytes changed')
    report = c.strict_json(Path(report_path).read_text())
    validate_report(report)
    c.require(report['runtime_commit']==c.COMMIT and report['source_sha256']==c.reference_hashes(),
              'Original navigation source differs')
    c.require(all(report[key] is True for key in ['original_inputs_unchanged','probe_lock_unchanged',
              'disposable_outputs_removed','reference_still_clean']) and report['exit_code']==0
              and all(command['exit_code']==0 for command in report['commands']), 'Original execution incomplete')
    for path,key in [(c.FIXTURE,'fixture_sha256'),(c.CORPUS,'corpus_sha256'),
                     (Path(c.__file__),'contract_sha256'),
                     (c.ROOT/'tests/migration_8_2_0/run_rollup_navigation_original.py','runner_sha256')]:
        c.require(c.digest(path)==report[key], 'Original observer source changed')
    c.require(c.digest(expected)==report['observations_sha256'], 'Original navigation output changed')
    return c.validate_results(c.strict_json(gzip.decompress(Path(expected).read_bytes()).decode()),
                              c.validate_corpus(c.strict_json(c.CORPUS.read_text())))


def controls(rows):
    count = 0
    def reject(callback):
        nonlocal count
        try:
            callback()
        except (ValueError,TypeError,KeyError):
            count += 1
        else:
            raise ValueError('Navigation corruption was accepted')
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    for key in cases[0]:
        broken = copy.deepcopy(cases)
        broken[0][key] = {'invalid':True}
        reject(lambda: c.validate_corpus(broken))
    for key in ['before','copy_after','id','steps']:
        broken = copy.deepcopy(rows)
        broken[0][key] = None
        reject(lambda: c.compare(broken,rows))
    for key in rows[0]['steps'][0]:
        broken = copy.deepcopy(rows)
        broken[0]['steps'][0][key] = 'altered'
        reject(lambda: c.compare(broken,rows))
    for broken in [rows[:-1],rows+[rows[0]],[],None]:
        reject(lambda: c.compare(broken,rows))
    report = c.strict_json((c.ORIGINAL/'report.json').read_text())
    for key in ['exit_code','runtime_commit','source_sha256','observations_sha256',
                'original_inputs_unchanged','disposable_outputs_removed','commands']:
        broken = dict(report)
        broken[key] = None
        reject(lambda: validate_report(broken))
    for text in ['{"x":1,"x":2}','{"x":NaN}','{"x":Infinity}']:
        reject(lambda: c.strict_json(text))
    with tempfile.TemporaryDirectory(prefix='teaql_navigation_controls_') as directory:
        owned = Path(directory)
        marker = owned/'executed'
        executable = owned/'candidate'
        executable.write_text('#!/bin/sh\ntouch "'+str(marker)+'"\n')
        executable.chmod(0o700)
        report['disposable_outputs_removed'] = False
        invalid = owned/'invalid.json'
        invalid.write_text(json.dumps(report,indent=2)+'\n')
        result = subprocess.run([sys.executable,*(['-O'] if sys.flags.optimize else []),str(Path(__file__)),
            '--reference-report',str(invalid),'--cpp',str(executable)],text=True,capture_output=True)
        c.require(result.returncode!=0 and not marker.exists(), 'Invalid original receipt started the candidate')
        count += 1
    c.require(not owned.exists(),'Consumed control outputs survived')
    return count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference-report',type=Path,default=c.ORIGINAL/'report.json')
    parser.add_argument('--expected',type=Path,default=c.ORIGINAL/'observations.json.gz')
    parser.add_argument('--cpp',type=Path)
    parser.add_argument('--controls',action='store_true')
    args = parser.parse_args()
    rows = original(args.reference_report,args.expected)
    if args.controls:
        print(json.dumps({'valid_observations':len(rows),'imported_corruptions_rejected':controls(rows),
                          'optimized':bool(sys.flags.optimize)}))
        return
    c.require(args.cpp is not None, 'A current candidate is required')
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    result = subprocess.run([str(args.cpp.resolve())],input=''.join(json.dumps(row)+'\n' for row in cases),
                            text=True,capture_output=True,timeout=180)
    c.require(result.returncode==0 and not result.stderr,'Candidate navigation execution failed')
    c.compare([c.strict_json(line) for line in result.stdout.splitlines()],rows)
    print(json.dumps({'matched':len(rows),'optimized':bool(sys.flags.optimize)}))


if __name__=='__main__':
    main()
