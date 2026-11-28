#!/usr/bin/env python3
"""Reject corrupt audit receipts and inputs under normal and optimized Python."""
import argparse
from copy import deepcopy
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from compare_model_json import ContractError,checked_json,equivalent
from compare_statistical_membership_governance import original_inputs,expected_corrected
from run_statistical_membership_audit_oracle import corpus_inputs

ROOT=Path(__file__).resolve().parents[2]
HERE=Path(__file__).resolve().parent


def main(expected_path):
    cases,original=original_inputs(expected_path)
    lock=checked_json((ROOT/'migration_targets.lock.json').read_text())['runtime']
    corpus=checked_json((HERE/'statistical_membership_audit_corpus.json').read_text())
    corrupt=[]
    for key,value in [('schema','wrong'),('runtime_commit','wrong'),('cases',[]),('cases',[corpus['cases'][0],corpus['cases'][0]])]:
        bad=deepcopy(corpus);bad[key]=value;corrupt.append(bad)
    for key,value in [('location',[]),('location','unknown'),('policy',[]),('policy','unknown'),('statistical',1),('extra',False)]:
        bad=deepcopy(corpus);bad['cases'][0]['input'][key]=value;corrupt.append(bad)
    flags=['-O'] if sys.flags.optimize else []
    with tempfile.TemporaryDirectory(prefix='teaql_membership_controls_') as directory:
        owned=Path(directory);path=owned/'corpus.json'
        for bad in corrupt:
            path.write_text(json.dumps(bad))
            try:corpus_inputs(path,lock['commit'])
            except ContractError:continue
            raise ContractError('Malformed membership corpus was accepted')
        path=owned/'original_observations.json'
        source=checked_json(expected_path.read_text())
        for mode in ['hash','identity','missing','extra','wrong_schema','receipt','changed_output']:
            bad=deepcopy(source)
            receipt=checked_json((expected_path.parent/'report.json').read_text())
            if mode=='hash':bad['corpus_sha256']='wrong'
            elif mode=='identity':bad['observations'][0]['name']='wrong'
            elif mode=='missing':bad['observations'].pop()
            elif mode=='extra':bad['observations'][0]['ignored']=True
            elif mode=='wrong_schema':bad['schema']='wrong'
            elif mode=='receipt':receipt['exit_code']=True
            else:bad['observations'][0]['output']['statements']=1000
            path.write_text(json.dumps(bad))
            (owned/'report.json').write_text(json.dumps(receipt))
            try:original_inputs(path)
            except ContractError:pass
            else:raise ContractError('Corrupted original audit was accepted')
            rejected=subprocess.run([sys.executable,*flags,str(HERE/'compare_statistical_membership_governance.py'),
                                     '--cpp',sys.executable,'--expected',str(path)],capture_output=True,text=True,timeout=30)
            if rejected.returncode==0 or 'Membership comparison rejected:' not in rejected.stderr:
                raise ContractError('CLI did not reject corrupted original audit before executing its candidate')
    corrected=0
    for case,output in zip(cases,original):
        expected=expected_corrected(case['input'],output)
        if case['input']['statistical'] and case['input']['location']!='filter':
            if equivalent(expected,output):
                raise ContractError('The correction must reject the original omitted-admission behavior')
            corrected+=1
    if corrected!=12:
        raise ContractError('Exactly twelve bounded exception cases are required')
    print(f'Validated {len(cases)} membership cases, {corrected} source-defect controls and {len(corrupt)+7} corpus/receipt controls')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--expected',type=Path,required=True)
    main(parser.parse_args().expected.resolve())
