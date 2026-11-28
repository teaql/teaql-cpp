"""Qualify complete inherited Context checks in ordinary and optimized Python."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_inherited_checker_oracle as gate
from run_generator_compiler import ROOT,load_worker


def main():
    job=load_worker();job.require(not sys.argv[1:],'Run every inherited Checker control')
    spec=importlib.util.spec_from_file_location('imported_inherited_checker',Path(gate.__file__))
    imported=importlib.util.module_from_spec(spec);spec.loader.exec_module(imported)
    original=job.strict_json(gate.ORIGINAL.read_bytes())
    source=(ROOT/'tests/parity/generated_inherited_checker_8_2_0_original.rs').read_bytes()
    kinds=['complete','artifact','source','model','reference','configuration','input','case',
        'case_order','case_id','ok_type','root_value','child_value','managed_rollback','repair',
        'finding','finding_human','finding_location','own_bound','custom_rejection','checks',
        'resolutions','fix_evidence','error_kind']
    refused=0
    def reject(call):
        nonlocal refused
        try:call()
        except (ValueError,RuntimeError,TypeError):refused+=1
        else:raise ValueError('Altered inherited Checker evidence was accepted')
    for module in [gate,imported]:
        before=module.canonical(original);module.observations(original,original,source)
        for kind in kinds:
            bad=copy.deepcopy(original);values=bad['maintainer_probe']['observation']
            rows={row['id']:row for row in values['cases']};first=values['cases'][0]
            invalid=rows['en/PriorityEntry/bound']
            if kind=='complete':bad['complete']=1
            elif kind=='artifact':bad['maintainer_probe']['artifacts']={}
            elif kind=='source':bad['maintainer_probe']['source_sha256']='0'*64
            elif kind=='model':bad['model_sha256']='0'*64
            elif kind=='reference':bad['references_after']['runtime_reference']='0'*40
            elif kind=='configuration':bad['configuration']={}
            elif kind=='input':values['input']+='\n'
            elif kind=='case':values['cases'].pop()
            elif kind=='case_order':values['cases'].reverse()
            elif kind=='case_id':first['id']+='/changed'
            elif kind=='ok_type':first['ok']=1
            elif kind=='root_value':first['after']['name']='changed evidence'
            elif kind=='child_value':rows['en/PriorityEntry/plain']['after']['quantity']=99
            elif kind=='managed_rollback':invalid['after']['stamp']='CHANGED'
            elif kind=='repair':rows['en/PriorityEntry/repair']['after']['note']='unrepaired'
            elif kind=='finding':invalid['error']['findings'].pop()
            elif kind=='finding_human':invalid['error']['human']+=' changed'
            elif kind=='finding_location':invalid['error']['findings'][0]['location']='changed'
            elif kind=='own_bound':rows['en/PriorityEntry/code_bound']['ok']=True
            elif kind=='custom_rejection':rows['en/PriorityEntry/checker']['error']['human']+=' changed'
            elif kind=='checks':first['checks'].append('changed')
            elif kind=='resolutions':first['resolutions'].append('changed')
            elif kind=='fix_evidence':first['fixEvidence'].append({'changed':True})
            elif kind=='error_kind':invalid['error']['kind']='Graph'
            job.require(module.canonical(bad)!=module.canonical(original),'A corruption must change its input: '+kind)
            reject(lambda:module.observations(bad,bad,source))
        reject(lambda:module.observations(original,original,bytearray(source)))
        reject(lambda:module.observations(original,original,source+b'\n'))
        reference=copy.deepcopy(original);reference['configuration']={}
        reject(lambda:module.observations(original,reference,source))
        previous=module.CORPUS
        with tempfile.TemporaryDirectory(prefix='teaql_inherited_checker_control_') as directory:
            path=Path(directory)/'cases.json';path.write_bytes(previous.read_bytes()+b'\n')
            try:
                module.CORPUS=path;reject(lambda:module.observations(original,original,source))
            finally:module.CORPUS=previous
        job.require(not Path(directory).exists(),'Remove owned control inputs')
        module.observations(original,original,source)
        job.require(module.canonical(original)==before,'Do not mutate admitted original evidence')
    job.require(refused==56,'Complete every direct/imported inherited Checker refusal')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize),direct_and_imported=True,
        complete_cases=16,corruptions_rejected=refused,whole_goal_complete=False)))


if __name__=='__main__':main()
