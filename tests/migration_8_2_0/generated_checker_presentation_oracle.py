"""Admit complete actual generated module findings from the locked reference."""
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_checker_factories_original_worker.json'
ORIGINAL_SHA256 = 'f19fd771739863c683cc5998c45774808701944c492a4045f5fe890700c33bf6'
CORPUS = ROOT / 'tests/parity/generated_checker_presentation_corpus_8_2_0.json'
CORPUS_SHA256 = 'f417e5814577d75c9c8218401159e24c8376b1c5dc9e481d583b2f061573ad90'


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def warning_lines(stderr):
    job = load_worker()
    job.require(type(stderr) is str, 'Require the actual textual warning stream')
    return [line for line in stderr.splitlines() if line.startswith('CHECKER_MESSAGE_')]


def observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete original module records and exact source bytes')
    values = validate_binding(oracle, reference, source)['observation']
    original = ORIGINAL.read_bytes()
    job.require(job.sha(original) == ORIGINAL_SHA256
                and canonical(oracle) == canonical(job.strict_json(original)),
                'Preserve the complete original generated module execution')
    corpus = CORPUS.read_bytes()
    job.require(job.sha(corpus) == CORPUS_SHA256, 'Keep all generated module cases and findings')
    fixtures = job.strict_json(corpus)
    job.require(fixtures['schema'] == 'teaql.cpp.generated_checker_presentation_cases.v1'
                and len(fixtures['cases']) == 32 and len(fixtures['findings']) == 6,
                'Require all factories, assembly paths, languages and finding kinds')
    job.require(type(values) is dict and set(values) == {'input', 'cases', 'retained'}
                and values['input'] == corpus.decode('utf-8')
                and type(values['cases']) is list and len(values['cases']) == 32,
                'Retain every complete generated module observation')
    for row, scene in zip(values['cases'], fixtures['cases']):
        job.require(type(row) is dict and set(row) == {'id', 'before', 'afterDrop'}
                    and row['id'] == scene['id'], 'Preserve generated module order and identity')
        for key in ['before', 'afterDrop']:
            job.require(type(row[key]) is list and len(row[key]) == 6
                and all(type(finding) is dict and set(finding) == {'id', 'human', 'debug', 'wire'}
                    and finding['id'] == fixture['id']
                    and type(finding['human']) is str and type(finding['debug']) is str
                    and type(finding['wire']) is list and len(finding['wire']) == 3
                    for finding, fixture in zip(row[key], fixtures['findings'])),
                    'Retain complete findings and three wire profiles')
    job.require(type(values['retained']) is list
                and [row['language'] for row in values['retained']] == ['en', 'fr', 'zh-CN', 'ja']
                and all(set(row) == {'language', 'findings'} and len(row['findings']) == 6
                        for row in values['retained']), 'Retain explicit destination-copy observations')
    return values


def require_artifact(candidate):
    job = load_worker()
    original = ORIGINAL.read_bytes()
    job.require(job.sha(original) == ORIGINAL_SHA256, 'Keep the artifact-producing reference receipt')
    expected = job.strict_json(original)['original_sources_before']['teaql/checker-model.json']
    job.require(type(candidate) is bytes and job.sha(candidate) == expected,
                'Require every byte of the original passive presentation artifact')
