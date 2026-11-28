"""Admit the complete locked-original public query observation set."""
import re

from run_generator_compiler import load_worker

CASES = ['default', 'minimal', 'statistics', 'foreign_key', 'nullable', 'boolean', 'gbk']


def validate_binding(oracle, reference, source):
    job = load_worker()
    job.require(oracle['schema'] == job.NATIVE_CAPABILITIES and oracle['complete'] is True
        and oracle['outcome'] == 'resolved' and oracle['owned_directory_removed'] is True
        and oracle['publication_directory_removed'] is True
        and oracle['model_sha256'] == reference['model_sha256']
        and oracle['references_before'] == oracle['references_after'] == reference['references_before']
        and oracle['original_sources_before'] == oracle['original_sources_after']
        and bool(oracle['original_sources_before'])
        and oracle['configuration'] == reference['configuration']
        and oracle['native_metadata'] == reference['native_metadata']
        and oracle['resolution_document']['schema'] == job.NATIVE_CONFIGURATION,
        'A complete original public probe must use the identical model/reference configuration')
    probe = oracle['maintainer_probe']
    job.require(type(probe['source']) is str and probe['source'].encode() == source
        and probe['source_sha256'] == job.sha(source)
        and probe['artifacts'] == oracle['observer_artifacts'] == oracle['configuration_artifacts']
            == oracle['native_artifacts'] == oracle['scalar_artifacts']
        and bool(probe['artifacts'])
        and all(type(path) is str and type(checksum) is str and re.fullmatch('[0-9a-f]{64}', checksum)
                for path, checksum in probe['artifacts'].items()),
        'The original public probe must retain its exact source and compiled artifact identity')
    return probe


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    job.require(type(values) is list and len(values) == len(CASES)
        and all(type(value) is dict and set(value) == {'id', 'query'}
                and type(value['id']) is str and type(value['query']) is str and bool(value['query'])
                for value in values)
        and [value['id'] for value in values] == CASES,
        'Every original public query case and complete raw Debug observation is required')
    return values
