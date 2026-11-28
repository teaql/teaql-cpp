"""Bind the exact trusted query metadata observer runtime transition."""
import re
import difflib
import json

import page_convenience_sources as parent
import module_factory_sources as foundation
from run_generator_compiler import ROOT, BASE, load_worker

PREDECESSOR = BASE / 'm6_query_metadata_observer_runtime_predecessor.json'
PREDECESSOR_SHA256 = '6a310dac632349fbc416dca67f551a47b42015ea4cc11043169152f8ec5e8d87'
CANDIDATE = BASE / 'm6_query_metadata_observer_runtime_candidate.json'
CANDIDATE_SHA256 = 'bf6373bdd478fbe12d4673739f8e8f1fc14f18ba44062c9c0f2efe10944effee'
MODIFIED = {'teaql_runtime/include/teaql/runtime/generated_service_executor.hpp'}
EXAMPLE_FORMAT_EXCLUSION = (
    b'# Keep the formally generated current example library byte-identical to its manifest.\n'
    b'examples/graph_save_console/cpp_lib_core/lib/*\n')
REGISTRY_PREDECESSOR = BASE / 'm7_registry_portability_predecessor.json'
REGISTRY_PREDECESSOR_SHA256 = '6d6c0ceef481881d02f65f253e700279f7c43772848a97c29dd1565cfef35f4b'
REGISTRY_CANDIDATE = BASE / 'm7_registry_portability_candidate.json'
REGISTRY_CANDIDATE_SHA256 = '6a763c682d74857837f5ce9983102b295791ab5af602991417e23ac55943bd8f'
FACADE_PREDECESSOR = BASE / 'm7_metadata_facade_predecessor.json'
FACADE_PREDECESSOR_SHA256 = 'b9ca06982c53dccc7248efcc32bbf6f718108492d6eb1001fe41db023dc785cf'
FACADE_CANDIDATE = BASE / 'm7_metadata_facade_candidate.json'
FACADE_CANDIDATE_SHA256 = '0e7cdb134d1eede0ae305bcaef3ddc5e90f280d49100b54f0f5767763a9d1b78'
RANGE_PREDECESSOR = BASE / 'm7_metadata_range_predecessor.json'
RANGE_PREDECESSOR_SHA256 = '30d19227f46f9e5f9d6f43cfec236f6858dbe811a4f458574d8be4b42f1c8bc3'
RANGE_CANDIDATE = BASE / 'm7_metadata_range_candidate.json'
RANGE_CANDIDATE_SHA256 = '2dedc704f68804090364ab9ca4f89eb5219a230f5ba2c164909b8b5ae70b50fd'
COLLECTION_PREDECESSOR = BASE / 'm7_metadata_collection_predecessor.json'
COLLECTION_PREDECESSOR_SHA256 = 'a5d5a6f9389bdc16bcfab76e483032037a775f1b23b7840dc3c4a6d4fbd795c3'
COLLECTION_CANDIDATE = BASE / 'm7_metadata_collection_candidate.json'
COLLECTION_CANDIDATE_SHA256 = '872d066401f28081e40cffb58378f8b9a4a02908af7da6ea4010fa3a78d74a63'
ACTIVE_CANDIDATE_SHA256 = 'ee0f93be5bd03699f6eded1a66259f7f1f9d39310c82a461dc2b5d7406cdc9dd'


def collection_compatibility_transition(before, after, previous):
    job = load_worker()
    owner = 'teaql_core/include/teaql/core/detail/metadata_fields.hpp'
    for document, checksum in [(before, COLLECTION_PREDECESSOR_SHA256),
                               (after, COLLECTION_CANDIDATE_SHA256)]:
        job.require(job.sha((json.dumps(document, indent=2) + '\n').encode()) == checksum,
                    'Preserve the exact reviewed collection compatibility source transition')
    job.require(before['schema'] == 'teaql.cpp.m7.metadata_collection_predecessor.v1'
        and before['parent_candidate_sha256'] == RANGE_CANDIDATE_SHA256
        and before['production_sha256'] == previous
        and before['all_owned_cpp_compilers_terminal'] is True
        and before['files'][owner]['sha256'] == previous[owner],
        'Bind the completed range candidate before the collection correction')
    expected = dict(previous)
    expected[owner] = job.sha(after['source'].encode())
    job.require(after['schema'] == 'teaql.cpp.m7.metadata_collection_candidate.v1'
        and after['parent_candidate_sha256'] == RANGE_CANDIDATE_SHA256
        and after['predecessor_sha256'] == COLLECTION_PREDECESSOR_SHA256
        and after['production_modified'] == [owner]
        and after['source_sha256'] == expected[owner]
        and after['production_sha256'] == expected
        and after['compatibility_restoration'] is True
        and after['ownership_domains_changed'] is False
        and after['execution_acceptance_claimed'] is False
        and after['whole_goal_complete'] is False,
        'Admit only the reviewed collection forwarding and arrow constraints')
    return expected


def range_compatibility_transition(before, after, previous):
    job = load_worker()
    owner = 'teaql_core/include/teaql/core/detail/metadata_fields.hpp'
    job.require(before.get('schema') == 'teaql.cpp.m7.metadata_range_predecessor.v1'
        and before.get('parent_candidate_sha256') == FACADE_CANDIDATE_SHA256
        and before.get('production_sha256') == previous
        and before.get('all_owned_cpp_compilers_terminal') is True
        and before.get('whole_goal_complete') is False, 'Preserve the complete terminal facade predecessor')
    for row in before['files'].values():
        job.require(type(row['source']) is str and job.sha(row['source'].encode()) == row['sha256'],
                    'Preserve every exact range/test/admission source preimage')
    image = before['files'][owner]
    job.require(image['sha256'] == previous[owner], 'Keep the previously qualified metadata field owner')
    source = image['source']
    for old, new in [
        ('    decltype(auto) operator*() const {',
         '    decltype(auto) operator*() const\n        requires requires(const value_type& v) { *v; }\n    {'),
        ('    decltype(auto) operator*() {',
         '    decltype(auto) operator*()\n        requires requires(value_type& v) { *v; }\n    {')]:
        job.require(source.count(old) == 1, 'Only the two original dereference overloads may change')
        source = source.replace(old, new, 1)
    expected = dict(previous)
    expected[owner] = job.sha(source.encode())
    difference = ''.join(difflib.unified_diff(image['source'].splitlines(True), source.splitlines(True),
        fromfile='before/' + owner, tofile='after/' + owner))
    job.require(after.get('schema') == 'teaql.cpp.m7.metadata_range_candidate.v1'
        and after.get('parent_candidate_sha256') == FACADE_CANDIDATE_SHA256
        and after.get('predecessor_sha256') == RANGE_PREDECESSOR_SHA256
        and after.get('production_modified') == [owner]
        and after.get('source') == source and after.get('source_sha256') == expected[owner]
        and after.get('diff') == difference and after.get('production_sha256') == expected
        and after.get('compatibility_restoration') is True
        and after.get('ownership_domains_changed') is False
        and after.get('execution_acceptance_claimed') is False
        and after.get('whole_goal_complete') is False, 'Admit only the exact constrained range compatibility fix')
    return expected


def facade_compatibility_transition(before, after, previous):
    job = load_worker()
    owners = ['teaql_core/include/teaql/core/json.hpp', 'teaql_core/include/teaql/core/value.hpp',
              'teaql_core/include/teaql/core/detail/metadata_fields.hpp']
    job.require(before.get('schema') == 'teaql.cpp.m7_metadata_facade_predecessor.v1'
        and before.get('production_sha256') == previous
        and before.get('all_owned_cpp_compilers_terminal') is True
        and before.get('whole_goal_complete') is False, 'Keep the complete prior facade state')
    for row in before['files'].values():
        job.require(type(row['source']) is str and job.sha(row['source'].encode()) == row['sha256'],
                    'Preserve complete facade/test/admission preimages')
    job.require(after.get('schema') == 'teaql.cpp.m7_metadata_facade_candidate.v1'
        and after.get('parent_candidate_sha256') == REGISTRY_CANDIDATE_SHA256
        and after.get('predecessor_sha256') == FACADE_PREDECESSOR_SHA256
        and after.get('production_modified') == owners and set(after.get('files', {})) == set(owners)
        and after.get('compatibility_restoration') is True
        and after.get('ownership_domains_changed') is False
        and after.get('execution_acceptance_claimed') is False
        and after.get('whole_goal_complete') is False, 'Bind the three reviewed facade owners only')
    expected = dict(previous)
    for name in owners:
        old, new = before['files'][name], after['files'][name]
        job.require(old['sha256'] == previous[name] and type(new['source']) is str
            and job.sha(new['source'].encode()) == new['sha256'] != old['sha256']
            and new['diff'] == ''.join(difflib.unified_diff(old['source'].splitlines(True),
                new['source'].splitlines(True), fromfile='before/' + name, tofile='after/' + name)),
            'Retain exact complete facade source transitions: ' + name)
        expected[name] = new['sha256']
    job.require(after.get('production_sha256') == expected, 'Every other production owner stays exact')
    return expected


def registry_portability_transition(before, after, previous):
    job = load_worker()
    owner = 'teaql_runtime/src/registry.cpp'
    job.require(before.get('schema') == 'teaql.cpp.m7_registry_portability_predecessor.v1'
        and before.get('production_sha256') == previous
        and before.get('all_owned_cpp_compilers_terminal') is True
        and before.get('whole_goal_complete') is False,
        'Preserve the exact prior registry/source state')
    for image in before['files'].values():
        job.require(type(image['source']) is str and job.sha(image['source'].encode()) == image['sha256'],
                    'Keep complete registry/probe/admission preimages')
    image = before['files'][owner]
    old = 'found == entities_.end() ? nullptr : found->second.symbols;'
    new = 'found == entities_.end() ? nullptr : found->second.symbols.read();'
    job.require(image['sha256'] == previous[owner] and image['source'].count(old) == 1,
                'Bind the one original conditional pointer read')
    expected_source = image['source'].replace(old, new)
    expected = dict(previous)
    expected[owner] = job.sha(expected_source.encode())
    job.require(after.get('schema') == 'teaql.cpp.m7_registry_portability_candidate.v1'
        and after.get('parent_candidate_sha256') == CANDIDATE_SHA256
        and after.get('predecessor_sha256') == REGISTRY_PREDECESSOR_SHA256
        and after.get('production_modified') == [owner]
        and after.get('source') == expected_source and after.get('source_sha256') == expected[owner]
        and after.get('production_sha256') == expected
        and after.get('runtime_semantics_changed') is False
        and after.get('execution_acceptance_claimed') is False
        and after.get('whole_goal_complete') is False,
        'Only the exact explicit pointer read may change current production sources')
    return expected


def example_formatting_source(actual, predecessor_sha256):
    """Admit only the exact generated-library exclusion after the sealed prefix."""
    job = load_worker()
    job.require(type(actual) is bytes and type(predecessor_sha256) is str
        and re.fullmatch('[0-9a-f]{64}', predecessor_sha256)
        and actual.endswith(EXAMPLE_FORMAT_EXCLUSION)
        and job.sha(actual[:-len(EXAMPLE_FORMAT_EXCLUSION)]) == predecessor_sha256,
        'Only the exact current generated example may extend formatting exclusions')
    return job.sha(actual)


def transition(before, after, previous, additional):
    job = load_worker()
    job.require(before['schema'] == 'teaql.cpp.query_metadata_observer_runtime_predecessor.v1'
        and before['production_sha256'] == previous and before['additional_sha256'] == additional
        and before['all_previous_children_terminal'] is True
        and before['semantic_acceptance_of_future_changes'] is False
        and before['whole_goal_complete'] is False, 'Preserve the complete prior terminal source state')
    for name, image in before['files'].items():
        job.require(type(name) is str and type(image['source']) is str
            and job.sha(image['source'].encode()) == image['sha256'], 'Keep every exact source preimage')
    for name in MODIFIED:
        job.require(before['files'][name]['sha256'] == previous[name],
                    'Bind each exact previous observer owner')
    current = after['production_sha256']
    job.require(after['schema'] == 'teaql.cpp.query_metadata_observer_runtime_candidate.v1'
        and after['parent_candidate_sha256'] == parent.CANDIDATE_SHA256
        and after['semantic_acceptance'] is False and after['whole_goal_complete'] is False
        and type(current) is dict and set(current) == set(previous)
        and after['production_added'] == []
        and type(after['production_modified']) is list and len(after['production_modified']) == 1
        and set(after['production_modified']) == MODIFIED
        and {name for name in current if current[name] != previous[name]} == MODIFIED
        and all(type(checksum) is str and re.fullmatch('[0-9a-f]{64}', checksum)
                for checksum in current.values()), 'Only the reviewed metadata observer may change')
    return current


def expected_sources():
    job = load_worker()
    previous = parent.expected_sources()
    _, additional = parent.parent.parent.parent.expected_sources()
    before, after = PREDECESSOR.read_bytes(), CANDIDATE.read_bytes()
    job.require(job.sha(before) == PREDECESSOR_SHA256 and job.sha(after) == CANDIDATE_SHA256,
                'Keep the immutable complete observer runtime transition')
    return transition(job.strict_json(before), job.strict_json(after), previous, additional)


def qualified_sources():
    job = load_worker()
    before, after = REGISTRY_PREDECESSOR.read_bytes(), REGISTRY_CANDIDATE.read_bytes()
    job.require(job.sha(before) == REGISTRY_PREDECESSOR_SHA256
        and job.sha(after) == REGISTRY_CANDIDATE_SHA256, 'Keep sealed registry portability inputs')
    previous = registry_portability_transition(job.strict_json(before), job.strict_json(after), expected_sources())
    before, after = FACADE_PREDECESSOR.read_bytes(), FACADE_CANDIDATE.read_bytes()
    job.require(job.sha(before) == FACADE_PREDECESSOR_SHA256
        and job.sha(after) == FACADE_CANDIDATE_SHA256, 'Keep sealed facade compatibility inputs')
    previous = facade_compatibility_transition(job.strict_json(before), job.strict_json(after), previous)
    before, after = RANGE_PREDECESSOR.read_bytes(), RANGE_CANDIDATE.read_bytes()
    job.require(job.sha(before) == RANGE_PREDECESSOR_SHA256
        and job.sha(after) == RANGE_CANDIDATE_SHA256, 'Keep sealed metadata range compatibility inputs')
    previous = range_compatibility_transition(job.strict_json(before), job.strict_json(after), previous)
    before, after = COLLECTION_PREDECESSOR.read_bytes(), COLLECTION_CANDIDATE.read_bytes()
    job.require(job.sha(before) == COLLECTION_PREDECESSOR_SHA256
        and job.sha(after) == COLLECTION_CANDIDATE_SHA256, 'Keep sealed collection compatibility inputs')
    previous = collection_compatibility_transition(job.strict_json(before), job.strict_json(after), previous)
    from build_declaration_sources import qualify
    return qualify(previous)


def current_sources():
    job = load_worker()
    expected = qualified_sources()
    actual = {}
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    job.require(not path.is_symlink(), 'A production owner cannot be a symbolic alias')
                    actual[str(path.relative_to(ROOT))] = job.sha(path.read_bytes())
    job.require(actual == expected, 'Keep every reviewed current production owner exact')
    _, additional = parent.parent.parent.parent.expected_sources()
    for name, checksum in additional.items():
        path = ROOT / name
        if name == '.clang-format-ignore':
            checksum = example_formatting_source(path.read_bytes(), checksum)
        if name in ('docs/module_exports.json', 'modules/tests/teaql_runtime_lookup.cpp'):
            from build_declaration_sources import validate_additional
            checksum = validate_additional(name, path.read_bytes(), checksum)
        job.require(path.is_file() and not path.is_symlink() and job.sha(path.read_bytes()) == checksum,
                    'Preserve every inherited registration and module catalog')
    _, _, inherited = foundation.expected_sources()
    for name, checksum in inherited['original_data_sha256'].items():
        job.require(job.sha((ROOT / name).read_bytes()) == checksum, 'Keep original source data unchanged')
    foundation.predecessor_sources()
    from build_declaration_sources import check_current
    check_current()
    return actual
