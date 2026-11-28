"""Literal public navigation construction/clearing against locked Rust Core."""
import argparse
import copy
import gzip
import json
from pathlib import Path
import subprocess
import sys
from rollup_navigation_inputs import ROOT, BASE, digest, strict_json, require

COMMIT = 'ebbc6c3ef3f241e4f35f4db997944fe31853cc51'
CORPUS = ROOT / 'tests/parity/rollup_navigation_corpus_8_2_0.json'
FIXTURE = ROOT / 'tests/parity/rollup_navigation_8_2_0_original.rs'
ORIGINAL = BASE / 'rollup_navigation_original'


def corpus():
    nav = {'kind':'navigation','relation':'kind'}
    other = {'kind':'navigation','relation':'other'}
    business = {'kind':'business'}
    scalar = {'kind':'scalar'}
    def node(kind, *args, **extra):
        return dict(kind=kind,args=list(args),**extra)
    trees = [None,nav,other,business,scalar,{'kind':'column'},
        {'kind':'navigation','relation':''}, node('and'),node('or'),node('and',nav),
        node('and',nav,nav),node('and',nav,business),node('and',business,nav),
        node('and',other,nav,business),node('or',nav),node('or',nav,business),
        node('or',business,nav),node('not',nav),node('is_null',nav),node('is_not_null',nav),
        node('and',node('or',nav,business),node('not',nav),other),
        node('function',nav,function='Identity'),node('function',nav,function='CountDistinct'),
        node('function',nav,business,function='Soundex'),{'kind':'nested_business'}]
    for op in ['Eq','Ne','Gt','Gte','Lt','Lte','Like','NotLike','In','NotIn','InLarge','NotInLarge']:
        trees += [node('binary',nav,scalar,op=op),node('binary',scalar,nav,op=op)]
    for index in range(3):
        parts = [scalar,scalar,scalar]
        parts[index] = nav
        trees.append(node('between',*parts))
    rows = []
    def add(**extra):
        row = dict(id=len(rows),tree=copy.deepcopy(nav),position='filter',relation='kind',identity='id',
                   wrap_not=0,graph_queries=1)
        row.update(extra)
        rows.append(row)
    for tree in trees:
        for relation in ['kind','other','missing','']:
            for identity in ['id','Custom Key']:
                add(tree=copy.deepcopy(tree),relation=relation,identity=identity)
    for position in ['filter','having','projection','order','relation','group']:
        for tree in [nav,business,{'kind':'column'}]:
            for depth in [62,63,64,65]:
                add(tree=copy.deepcopy(tree),position=position,wrap_not=depth)
    for count in [63,64,65,66]:
        add(graph_queries=count)
    add(identity='')
    return rows


def validate_corpus(value):
    require(json.dumps(value,sort_keys=True,allow_nan=False)==json.dumps(corpus(),sort_keys=True,allow_nan=False),
            'Complete literal navigation corpus differs')
    return value


def reference_hashes():
    reference = ROOT / '.reference/teaql_rs_8_2_0'
    names = subprocess.check_output(['git','-C',str(reference),'ls-files'],text=True).splitlines()
    return {name:digest(reference/name) for name in names if name.endswith(('.rs','Cargo.toml','Cargo.lock'))}


def validate_results(rows, cases):
    require(type(rows) is list and len(rows)==len(cases), 'Incomplete navigation observations')
    for case,row in zip(cases,rows,strict=True):
        require(type(row) is dict and set(row)=={'id','before','copy_after','steps'}
                and type(row['id']) is int and row['id']==case['id'], 'Navigation identity/schema differs')
        require(type(row['before']) is str and row['before'].startswith('SelectQuery { provenance: ')
                and row['copy_after']==row['before'], 'Clearing must isolate the copied query')
        require(type(row['steps']) is list and len(row['steps'])==2, 'Both repeated clears must execute')
        previous = row['before']
        for step in row['steps']:
            require(type(step) is dict and set(step)=={'error','debug','pretty','filter'}, 'Clear observation schema differs')
            require(step['error'] is None or type(step['error']) is str, 'Clear error shape differs')
            require(all(type(step[key]) is str and step[key] for key in ['debug','pretty','filter']),
                    'Preserve complete raw clear diagnostics')
            if step['error'] is not None:
                require(step['debug']==previous, 'Rejected clearing must preserve the complete query')
            previous = step['debug']
        require(row['steps'][0]==row['steps'][1], 'Clearing must be idempotent')
    return rows


def compare(actual, original):
    validate_results(actual,validate_corpus(strict_json(CORPUS.read_text())))
    for value, expected in zip(actual,original,strict=True):
        require(value==expected, 'Navigation differs at case ' + str(value['id']))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cpp',type=Path,required=True)
    parser.add_argument('--expected',type=Path,required=True)
    args = parser.parse_args()
    cases = validate_corpus(strict_json(CORPUS.read_text()))
    reference = validate_results(strict_json(gzip.decompress(args.expected.read_bytes()).decode()),cases)
    result = subprocess.run([str(args.cpp.resolve())],input=''.join(json.dumps(case)+'\n' for case in cases),
                            text=True,capture_output=True,timeout=180)
    require(result.returncode==0 and not result.stderr, 'Candidate navigation execution failed')
    compare([strict_json(line) for line in result.stdout.splitlines()],reference)
    print(json.dumps({'matched':len(cases),'optimized':bool(sys.flags.optimize)}))


if __name__=='__main__':
    main()
