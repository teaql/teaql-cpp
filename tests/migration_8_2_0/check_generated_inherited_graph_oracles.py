"""Exercise raw/prepared inherited evidence through optimized-safe admission."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_inherited_graph_oracle as raw
import generated_inherited_graph_prepared_oracle as prepared
from run_generator_compiler import ROOT, load_worker


def main():
    job=load_worker()
    job.require(not sys.argv[1:],'Run every inherited graph admission control')
    kinds=['complete','artifact','source','model','reference','configuration','input','case',
        'case_order','case_id','profile','outcome_type','pending_version','pending_after',
        'storage_root','storage_leaf','e_sql','sql','wire_alias','owner_wire','human',
        'audit','audit_privacy','policy','checks','resolutions','fix_evidence','preparation']
    refused=0

    def reject(call):
        nonlocal refused
        try:call()
        except (ValueError,RuntimeError,TypeError):refused+=1
        else:raise ValueError('Altered inherited evidence was accepted')

    for gate,suffix in [(raw,''),(prepared,'_prepared')]:
        spec=importlib.util.spec_from_file_location('imported_inherited'+suffix,Path(gate.__file__))
        imported=importlib.util.module_from_spec(spec)
        spec.loader.exec_module(imported)
        original=job.strict_json(gate.ORIGINAL.read_bytes())
        source=(ROOT/('tests/parity/generated_inherited_graph'+suffix+'_8_2_0_original.rs')).read_bytes()
        for module in [gate,imported]:
            before=module.canonical(original)
            module.observations(original,original,source)
            for kind in kinds:
                bad=copy.deepcopy(original)
                values=bad['maintainer_probe']['observation'];first=values['cases'][0]
                rows={row['id']:row for row in values['cases']};success=rows['en/root']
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
                elif kind=='profile':values['profile']='CamelCase'
                elif kind=='outcome_type':success['outcome']['ok']=1
                elif kind=='pending_version':first['before']['changes'][0]['originalVersion']=99
                elif kind=='pending_after':first['after']['changes'].append({'changed':True})
                elif kind=='storage_root':first['stored']['document']['rows'][0]['name']='changed evidence'
                elif kind=='storage_leaf':first['stored']['priorityDocument']['rows'][0]['code']='CHANGED'
                elif kind=='e_sql':first['beforeView']['eStatements']=1
                elif kind=='sql':first['beforeView']['sql'].append('changed SQL')
                elif kind=='wire_alias':first['beforeView']['json']['value']['Name']='changed wire'
                elif kind=='owner_wire':first['beforeView']['ownerJson']['value']['Name']='changed owner'
                elif kind=='human':rows['en/deny']['outcome']['error']['human']+=' changed'
                elif kind=='audit':success['audits'].pop()
                elif kind=='audit_privacy':
                    field=next(item for item in success['audits'][0]['fields'] if item['name']=='name')
                    field['masked']=not field['masked']
                elif kind=='policy':first['plans'].append({'changed':True})
                elif kind=='checks':first['checks'].append('changed')
                elif kind=='resolutions':first['resolutions'].append('changed')
                elif kind=='fix_evidence':first['fixEvidence'].append({'changed':True})
                elif kind=='preparation':
                    if suffix:first['preparation']['pending']['changes'][0]['values']['created_by']='changed'
                    else:first['preparation']={'changed':True}
                job.require(module.canonical(bad)!=module.canonical(original),
                            'A corruption must change its input: '+kind)
                reject(lambda:module.observations(bad,bad,source))
            reject(lambda:module.observations(original,original,bytearray(source)))
            reject(lambda:module.observations(original,original,source+b'\n'))
            reference=copy.deepcopy(original);reference['configuration']={}
            reject(lambda:module.observations(original,reference,source))
            previous=module.CORPUS
            with tempfile.TemporaryDirectory(prefix='teaql_inherited_controls_') as directory:
                path=Path(directory)/'cases.json';path.write_bytes(previous.read_bytes()+b'\n')
                try:
                    module.CORPUS=path
                    reject(lambda:module.observations(original,original,source))
                finally:module.CORPUS=previous
            job.require(not Path(directory).exists(),'Remove every owned control input')
            module.observations(original,original,source)
            job.require(module.canonical(original)==before,'Preserve admitted original evidence')
    job.require(refused==128,'Complete all raw/prepared direct/imported refusals')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize),direct_and_imported=True,
        complete_cases_per_path=28,paths=2,corruptions_rejected=refused,whole_goal_complete=False)))


if __name__=='__main__':main()
