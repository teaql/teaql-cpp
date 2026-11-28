#!/usr/bin/env python3
"""Generate deterministic public count, request-adapter and facet contract inputs."""
import json
from pathlib import Path

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]


def main():
    cases=[]
    def add(name, values):
        cases.append({'name':name,'input':values})
    flags=['group','having','partition','field_count','other_aggregate','expression','relations','object_group']
    aliases=['count','total','sum','quoted"\\alias','统计总数','']
    for index in range(256):
        data={'action':'count','alias':aliases[index%len(aliases)],'root_bound':bool(index%2),
              'native':bool(index%3),'marker':index%7!=0,'count':index%13!=0,'enhancements':index%5==0}
        data.update({key:bool(index&(1<<bit)) for bit,key in enumerate(flags)})
        if index%11==0:
            data['marker_alias']='unrelated'
        add(f'count_{index:03}',data)
    for index in range(64):
        data={'action':'exact','alias':aliases[index%len(aliases)],'root_bound':bool(index%2),'native':bool(index%3),
              'enhancements':True,'relations':True}
        data.update({key:bool(index&(1<<bit)) for bit,key in enumerate(['group','having','partition','object_group','other_aggregate','expression'])})
        add(f'exact_{index:03}',data)
    comments=[None,'Read visible children','',' \n ','读取子对象']
    for index in range(40):
        data={'action':'adapters','native':bool(index%2),'child_bound':bool(index%3),'alias':aliases[index%len(aliases)],'nested':index%3}
        local=comments[index%len(comments)]
        if local is not None:
            data['local_comment']=local
        if index%4==0:
            data['selection_comment']='Selected child override'
        add(f'adapter_{index:03}',data)
    for index in range(96):
        data={'action':'facets','native':bool(index%2),'include_all':bool(index%3),'root_bound':bool(index%2),
              'child_bound':bool(index%3),'alias':aliases[index%len(aliases)],'nested':index%3,
              'missing_relation':index%17==0,'missing_entity':index%19==0,'failure':index%13==0}
        local=comments[index%len(comments)]
        if local is not None:
            data['local_comment']=local
        if index%7==0:
            data['selection_comment']='Options-owned comment'
        add(f'facet_{index:03}',data)
    for field in ['comment','purpose']:
        for index,value in enumerate(['',' \n ','\u0085']):
            for action in ['count','facets']:
                add(f'invalid_{field}_{index}_{action}',{'action':action,field:value})
    target={'schema':'teaql.cpp.runtime_helper_differential_corpus.v1',
            'runtime_commit':json.loads((ROOT/'migration_targets.lock.json').read_text())['runtime']['commit'],'cases':cases}
    (HERE/'runtime_helper_differential_corpus.json').write_text(json.dumps(target,indent=2,ensure_ascii=False)+'\n')
    print(f'Generated {len(cases)} public helper cases')


if __name__=='__main__':
    main()
