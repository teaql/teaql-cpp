"""Retain complete sample Info records and validate actual C++ emission locations."""
import copy

import custom_sample_oracle as original
from run_generator_compiler import ROOT, load_worker

CPP_TARGET = 'cpp_custom_sample_8_2_0::sample_data'
HEADER = ROOT / 'teaql_runtime/include/teaql/runtime/generated_sample_data.hpp'


def canonical(value):
    return original.canonical(value)


def observations(oracle, reference, source):
    return original.observations(oracle, reference, source)


def cpp_observations(oracle, reference, source):
    values = copy.deepcopy(observations(oracle, reference, source))
    job = load_worker()
    for case in values['cases']:
        for entry in case['value']['rounds']:
            for record in entry['source_records']:
                job.require(record['target'] == original.INFO_TARGET,
                            'Only the declared actual original target has a native spelling')
                record['target'] = CPP_TARGET
    return values


def comparison(actual, expected):
    job = load_worker()
    job.require(type(actual) is dict and set(actual) == {'input', 'family', 'cases'}
        and actual['input'] == expected['input'] and actual['family'] == expected['family']
        and type(actual['cases']) is list and len(actual['cases']) == len(expected['cases']),
        'Keep the complete source-aware current input scope')
    lines = HEADER.read_text().splitlines()
    for case, reference in zip(actual['cases'], expected['cases']):
        job.require(type(case) is dict and set(case) == {'id', 'value'} and case['id'] == reference['id']
            and len(case['value']['rounds']) == len(reference['value']['rounds']),
            'Keep all actual source-aware sample calls')
        for entry, reference_entry in zip(case['value']['rounds'], reference['value']['rounds']):
            sources = entry['native_sources']
            records = entry['source_records']
            job.require(type(sources) is list and len(sources) == len(records)
                and canonical(records) == canonical(reference_entry['source_records']),
                'Every complete real Info record has its own actual native source')
            for source, record in zip(sources, records):
                job.require(type(source) is dict and set(source) == {'file', 'function', 'line', 'column'}
                    and source['file'] == str(HEADER) and type(source['function']) is str
                    and type(source['line']) is int and 1 <= source['line'] <= len(lines)
                    and type(source['column']) is int and source['column'] >= 0,
                    'Retain actual C++ source coordinates and exact JSON types')
                line = lines[source['line'] - 1]
                job.require('sample_info(' in line
                    and (source['column'] == 0 or line[source['column'] - 1:].startswith('sample_info(')),
                    'Native coordinates must identify a real qualified emission call site')
                sequence = record['message'].startswith(('Starting sample data generation.',
                    'Sample data generation completed successfully.'))
                owner = 'GeneratedSampleSequenceOperation' if sequence else 'GeneratedSampleModelOperation'
                job.require(owner in source['function'] and '::poll(' in source['function'],
                            'Source functions must identify the actual sequence/model emission owner')
    value = copy.deepcopy(actual)
    for case in value['cases']:
        for entry in case['value']['rounds']:
            del entry['native_sources']
    job.require(canonical(value) == canonical(expected),
                'Keep every business, hook, plan, audit, SQL, Info, error and close field exact')
    return value
