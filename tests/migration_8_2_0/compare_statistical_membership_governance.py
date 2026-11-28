#!/usr/bin/env python3
"""Qualify exact retained cases and the bounded non-filter Policy correction."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
from compare_model_json import ContractError,checked_json,equivalent
from compare_runtime_helper_differential import digest
from run_statistical_membership_audit_oracle import corpus_inputs

ROOT=Path(__file__).resolve().parents[2]
HERE=Path(__file__).resolve().parent
EXCEPTION='STATISTICAL_MEMBERSHIP_NONFILTER_POLICY_8_2_0'


def original_inputs(expected_path):
    lock=checked_json((ROOT/'migration_targets.lock.json').read_text())['runtime']
    cases=corpus_inputs(HERE/'statistical_membership_audit_corpus.json',lock['commit'])
    expected=checked_json(expected_path.read_text())
    if (not isinstance(expected,dict) or expected.get('schema')!='teaql.cpp.statistical_membership_audit_observations.v1'
        or expected.get('runtime_commit')!=lock['commit'] or expected.get('corpus_sha256')!=digest(HERE/'statistical_membership_audit_corpus.json')
        or expected.get('fixture_sha256')!=digest(HERE/'original_statistical_membership_audit.rs')
        or not isinstance(expected.get('observations'),list) or len(expected['observations'])!=len(cases)):
        raise ContractError('The complete exact-source membership audit is required')
    outcomes=[]
    for case,observation in zip(cases,expected['observations']):
        if (not isinstance(observation,dict) or set(observation)!={'name','output'} or observation['name']!=case['name']
            or not isinstance(observation['output'],dict)):
            raise ContractError('Membership observations must retain ordered identities')
        outcomes.append(observation['output'])
    receipt=checked_json((expected_path.parent/'report.json').read_text())
    if (not isinstance(receipt,dict) or receipt.get('schema')!='teaql.cpp.statistical_membership_audit_qualification.v1' or type(receipt.get('exit_code')) is not int
        or receipt['exit_code']!=0 or receipt.get('matched')!=len(cases) or receipt.get('mismatches')!=[]
        or receipt.get('original_observations_sha256')!=digest(expected_path) or receipt.get('runtime_commit')!=lock['commit']
        or receipt.get('production_sources_unchanged') is not True or receipt.get('reference_hashes_unchanged') is not True):
        raise ContractError('An original audit receipt must bind every retained outcome')
    reference=ROOT/lock['reference']
    if subprocess.check_output(['git','-C',str(reference),'rev-parse','HEAD'],text=True).strip()!=lock['commit'] or subprocess.check_output(['git','-C',str(reference),'status','--porcelain'],text=True).strip():
        raise ContractError('The exact reference must remain clean')
    hashes=expected.get('reference_source_hashes')
    if not isinstance(hashes,dict) or not hashes:
        raise ContractError('Original source hashes are required')
    for name,checksum in hashes.items():
        if not isinstance(name,str) or name.startswith('/') or '..' in Path(name).parts or digest(reference/name)!=checksum:
            raise ContractError('The audit reference changed')
    return cases,outcomes


def expected_corrected(data,original):
    if not data['statistical'] or data['location']=='filter':
        return original
    expected={'policy_entities':['School','Kind'],'policy_comments':['Audit query','Read membership population'],
              'statements':1,'error':None,'rows':original['rows']}
    if data['policy'] in {'deny','rewrite'}:
        expected.update(statements=0,error='Runtime',rows=None)
    elif data['policy']=='restrict':
        if data['location']=='projection':
            expected['rows']=[{'id':index,'visible':int(index<=4)} for index in range(1,6)]
        elif data['location']=='order':
            expected['rows']=[{'id':index} for index in [5,1,2,3,4]]
        elif data['location']=='having':
            expected['rows']=[{'kind_id':1001,'schools':4}]
    return expected


def compare(binary,expected_path):
    cases,originals=original_inputs(expected_path)
    payload=''.join(json.dumps(case['input'])+'\n' for case in cases)
    step=subprocess.run([str(binary)],input=payload,text=True,capture_output=True,timeout=90)
    if step.returncode or len(step.stdout.splitlines())!=len(cases):
        raise ContractError('Every membership case must produce one complete observation')
    actual=[checked_json(line) for line in step.stdout.splitlines()]
    failed=[case['name'] for case,original,current in zip(cases,originals,actual)
            if not equivalent(expected_corrected(case['input'],original),current)]
    if failed:
        raise ContractError(f'Membership governance differs from its exact/corrected contract: {failed}')
    changed=sum(case['input']['statistical'] and case['input']['location']!='filter' for case in cases)
    print(f'Membership governance: {len(cases)-changed} exact original cases and {changed} corrected cases; exception {EXCEPTION}')
    return actual


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cpp',type=Path,required=True)
    parser.add_argument('--expected',type=Path,required=True)
    args=parser.parse_args()
    try:
        compare(args.cpp.resolve(),args.expected.resolve())
    except (ContractError,OSError,subprocess.SubprocessError) as error:
        print(f'Membership comparison rejected: {error}',file=sys.stderr)
        raise SystemExit(1)
