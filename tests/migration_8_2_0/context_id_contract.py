"""Actual Context ID methods, real error formatting and inheritance metadata."""
import argparse
import gzip
import json
from pathlib import Path
import subprocess
import sys
from m1_exit_inputs import ROOT, BASE, digest, strict_json, require

COMMIT = 'ebbc6c3ef3f241e4f35f4db997944fe31853cc51'
CORPUS = ROOT/'tests/parity/context_id_corpus_8_2_0.json'
FIXTURE = ROOT/'tests/parity/context_id_8_2_0_original.rs'
ORIGINAL = BASE/'context_id_original'
NOTICE = ('TeaQL telemetry: supported, disabled. Enable full masked diagnostics with '
          'TEAQL_TELEMETRY_ENABLED=true TEAQL_TELEMETRY_SERVICE_NAME=<application-name> '
          'TEAQL_TELEMETRY_OTLP_ENDPOINT=<collector-url>\n')


def corpus():
    rows = []
    modes = [('none',0),('fixed',0),('fixed',1),('fixed',18446744073709551615),
             ('error',0),('counter',18446744073709551614),('counter',18446744073709551615),('family',0)]
    for metadata in ['none','all','leaf']:
        for mode,seed in modes:
            actions = [{'op':operation,'entity':name} for name in
                       ['School','Academy','TrainingAcademy','Unrelated'] for operation in ['generate','next']]
            actions += [{'op':'metadata','root':'OtherSchool'}]
            actions += [{'op':operation,'entity':name} for name in
                        ['TrainingAcademy','Academy','','  Unknown  ','学校'] for operation in ['generate','next']]
            rows.append({'id':len(rows),'mode':mode,'seed':seed,'metadata':metadata,'actions':actions})
    return rows


def validate_corpus(value):
    require(json.dumps(value,sort_keys=True,allow_nan=False)==json.dumps(corpus(),sort_keys=True,allow_nan=False),
            'Complete literal Context ID corpus differs')
    return value


def reference_hashes():
    reference = ROOT/'.reference/teaql_rs_8_2_0'
    names = subprocess.check_output(['git','-C',str(reference),'ls-files'],text=True).splitlines()
    return {name:digest(reference/name) for name in names if name.endswith(('.rs','Cargo.toml','Cargo.lock'))}


def validate_result(value, optional=False):
    require(type(value) is dict and type(value.get('ok')) is bool,'ID result shape differs')
    if value['ok']:
        require(set(value)=={'ok','value'} and ((optional and value['value'] is None) or
                (type(value['value']) is int and 0<=value['value']<=18446744073709551615)),
                'Complete integer/optional ID result required')
    else:
        require(set(value)=={'ok','error'} and type(value['error']) is str and
                value['error'].startswith('id generation error: '),'Actual RuntimeError display required')


def validate_results(rows,cases):
    require(type(rows) is list and len(rows)==len(cases),'Incomplete Context ID observations')
    for case,row in zip(cases,rows,strict=True):
        require(type(row) is dict and set(row)=={'id','steps','fallback_after'} and
                type(row['id']) is int and row['id']==case['id'],'Context ID observation identity differs')
        require(type(row['steps']) is list and len(row['steps'])==len(case['actions']),'Every actual Context method must execute')
        for action,step in zip(case['actions'],row['steps'],strict=True):
            require(type(step) is dict and set(step)=={'result','calls'} and type(step['calls']) is list
                    and all(type(name) is str for name in step['calls']),'ID generator callback observations differ')
            if action['op']=='metadata':
                require(step['result']=={'changed_metadata':True},'Actual metadata replacement required')
            else:
                validate_result(step['result'],action['op']=='generate')
                if action['op']=='next' and step['result']['ok']:
                    require(step['result']['value']!=0,'Admitted next IDs must be nonzero')
        validate_result(row['fallback_after'])
    return rows


def compare(actual,expected):
    validate_results(actual,validate_corpus(strict_json(CORPUS.read_text())))
    for row,original in zip(actual,expected,strict=True):
        require(row==original,'Complete Context ID observation differs at case '+str(row['id']))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cpp',type=Path,required=True)
    parser.add_argument('--expected',type=Path,required=True)
    args = parser.parse_args()
    cases = validate_corpus(strict_json(CORPUS.read_text()))
    expected = validate_results(strict_json(gzip.decompress(args.expected.read_bytes()).decode()),cases)
    result = subprocess.run([str(args.cpp.resolve())],input=''.join(json.dumps(row)+'\n' for row in cases),
                            text=True,capture_output=True,timeout=120)
    require(result.returncode==0 and not result.stderr,'Candidate Context ID execution failed')
    compare([strict_json(line) for line in result.stdout.splitlines()],expected)
    print(json.dumps({'matched_sequences':len(cases),'method_steps':sum(len(row['actions']) for row in cases),
                      'optimized':bool(sys.flags.optimize)}))


if __name__=='__main__':
    main()
