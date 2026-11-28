"""Validate complete locked-original Context rendering observations."""
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'checker_projection_public_original_worker.json'
ORIGINAL_SHA256 = 'ae190f76a63814589532bdf2b8604cfee3461328fce9c18b9ca0a3ec0546c25e'
CORPUS = ROOT / 'tests/parity/checker_projection_corpus_8_2_0.json'
CORPUS_SHA256 = '770d33b43f844bb73da94c85da3b5f76c6e64522125a28e730d55af86a4de03b'


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete Context rendering compiler records and source bytes')
    values = validate_binding(oracle, reference, source)['observation']
    raw = ORIGINAL.read_bytes()
    job.require(job.sha(raw) == ORIGINAL_SHA256 and canonical(oracle) == canonical(job.strict_json(raw)),
                'Preserve every measured original Context rendering operation')
    corpus = CORPUS.read_bytes()
    job.require(job.sha(corpus) == CORPUS_SHA256, 'Keep the complete Context rendering corpus')
    fixtures = job.strict_json(corpus)
    job.require(fixtures['schema'] == 'teaql.cpp.checker_rendering_cases.v1'
        and len(fixtures['cases']) == 33, 'Require every Context rendering scene')
    job.require(type(values) is dict and set(values) == {'input', 'profiles'}
        and values['input'] == corpus.decode('utf-8') and type(values['profiles']) is list
        and len(values['profiles']) == len(fixtures['profiles']),
        'Retain the complete inputs and isolated rendering profiles')
    count = 0
    for profile, recipe in zip(values['profiles'], fixtures['profiles']):
        job.require(type(profile) is dict and set(profile) == {'id', 'cases'}
            and profile['id'] == recipe['name'] and type(profile['cases']) is list,
            'Preserve every rendering profile identity and order')
        scenes = [row for row in fixtures['cases'] if profile['id'] in row['profiles']]
        job.require(len(profile['cases']) == len(scenes), 'Retain every profile scene')
        for row, scene in zip(profile['cases'], scenes):
            job.require(type(row) is dict and set(row) == {'observation', 'warnings'}
                and type(row['warnings']) is list and all(type(item) is str for item in row['warnings'])
                and type(row['observation']) is dict
                and set(row['observation']) == {'id', 'snapshots', 'cachedSource'}
                and row['observation']['id'] == scene['id']
                and type(row['observation']['snapshots']) is list
                and len(row['observation']['snapshots']) == len(scene['steps']),
                'Retain whole findings, snapshots, cached sources and warnings')
        count += len(scenes)
    job.require(count == 99, 'Require all 99 isolated original executions')
    return values
