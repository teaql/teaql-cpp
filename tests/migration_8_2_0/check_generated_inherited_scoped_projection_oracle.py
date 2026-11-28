"""Qualify complete integrated projection/root rejections in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile
import generated_inherited_scoped_projection_oracle as gate
from run_generator_compiler import ROOT,load_worker


def main():
    job=load_worker();job.require(not sys.argv[1:],'Run all inherited projection controls')
    spec=importlib.util.spec_from_file_location('imported_inherited_scoped_projection',Path(gate.__file__))
    imported=importlib.util.module_from_spec(spec);spec.loader.exec_module(imported)
    original=job.strict_json(gate.ORIGINAL.read_bytes())
    source=(ROOT/'tests/parity/generated_inherited_scoped_projection_8_2_0_original.rs').read_bytes()
    kinds=['complete','artifact','source','model','reference','configuration','input','case',
        'order','profile','outcome','finding','human','pending','version','before_storage',
        'after_storage','e_sql','wire','sql','checks','resolutions','audit','policy']
    refused=0
    def reject(call):
        nonlocal refused
        try:call()
        except (ValueError,RuntimeError,TypeError):refused+=1
        else:raise ValueError('Altered projection evidence was accepted')
    for module in [gate,imported]:
        before=module.canonical(original);module.observations(original,original,source)
        for kind in kinds:
            bad=copy.deepcopy(original);values=bad['maintainer_probe']['observation'];first=values['cases'][0]
            if kind=='complete':bad['complete']=1
            elif kind=='artifact':bad['maintainer_probe']['artifacts']={}
            elif kind=='source':bad['maintainer_probe']['source_sha256']='0'*64
            elif kind=='model':bad['model_sha256']='0'*64
            elif kind=='reference':bad['references_after']['runtime_reference']='0'*40
            elif kind=='configuration':bad['configuration']={}
            elif kind=='input':values['input']+='\n'
            elif kind=='case':values['cases'].pop()
            elif kind=='order':values['cases'].reverse()
            elif kind=='profile':values['profile']='CamelCase'
            elif kind=='outcome':first['outcome']['ok']=True
            elif kind=='finding':first['outcome']['error']['findings'].pop()
            elif kind=='human':first['outcome']['error']['human']+=' changed'
            elif kind=='pending':first['before']['changes'].append({'changed':True})
            elif kind=='version':first['before']['changes'][0]['originalVersion']=99
            elif kind=='before_storage':first['beforeRows']['document']['rows'][0]['name']='changed'
            elif kind=='after_storage':first['stored']['priorityDocument']['rows'][0]['code']='CHANGED'
            elif kind=='e_sql':first['beforeView']['eStatements']=1
            elif kind=='wire':first['beforeView']['json']['value']['Name']='changed'
            elif kind=='sql':first['beforeView']['sql'].append('changed')
            elif kind=='checks':first['checks'].append('changed')
            elif kind=='resolutions':first['resolutions'].append('changed')
            elif kind=='audit':first['audits'].append({'changed':True})
            elif kind=='policy':first['plans'].append({'changed':True})
            job.require(module.canonical(bad)!=module.canonical(original),'A corruption must change its input: '+kind)
            reject(lambda:module.observations(bad,bad,source))
        reject(lambda:module.observations(original,original,bytearray(source)))
        reject(lambda:module.observations(original,original,source+b'\n'))
        reference=copy.deepcopy(original);reference['configuration']={}
        reject(lambda:module.observations(original,reference,source))
        previous=module.CORPUS
        with tempfile.TemporaryDirectory(prefix='teaql_inherited_projection_control_') as directory:
            path=Path(directory)/'cases.json';path.write_bytes(previous.read_bytes()+b'\n')
            try:
                module.CORPUS=path;reject(lambda:module.observations(original,original,source))
            finally:module.CORPUS=previous
        job.require(not Path(directory).exists(),'Remove owned projection inputs')
        module.observations(original,original,source)
        job.require(module.canonical(original)==before,'Preserve the original projection evidence')
    job.require(refused==56,'Complete all direct/imported projection refusals')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize),direct_and_imported=True,
        complete_cases=2,corruptions_rejected=refused,whole_goal_complete=False)))


if __name__=='__main__':main()
