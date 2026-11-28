"""Admit the missing module name and SQLite usage requirement, without body changes."""
import hashlib
import json

from run_generator_compiler import ROOT, BASE, load_worker

PREDECESSOR = BASE / 'm7_build_declarations_predecessor.json'
PREDECESSOR_SHA256 = '7e5d83ecc8c6d3e2f0f286e9e34777d88d41e7acdafbefdc4274335a359bcf21'
PARENT_SHA256 = '872d066401f28081e40cffb58378f8b9a4a02908af7da6ea4010fa3a78d74a63'
OWNER = 'teaql_runtime/src/lib.cppm'
LOOKUP = 'modules/tests/teaql_runtime_lookup.cpp'
CATALOG = 'docs/module_exports.json'
SQLITE = 'teaql_provider_sqlite/CMakeLists.txt'
PATHS = (OWNER, LOOKUP, CATALOG, SQLITE)


def predecessor():
    job = load_worker()
    raw = PREDECESSOR.read_bytes()
    job.require(hashlib.sha256(raw).hexdigest() == PREDECESSOR_SHA256,
                'Keep the complete declaration preimages unchanged')
    value = job.strict_json(raw)
    job.require(value['schema'] == 'teaql.cpp.m7.build_declarations_predecessor.v1'
                and value['parent_candidate_sha256'] == PARENT_SHA256,
                'Keep the qualified collection predecessor')
    return value


def expected_source(name):
    job = load_worker()
    job.require(name in PATHS, 'Unknown declaration transition owner')
    image = predecessor()['files'][name]
    source = image['source']
    job.require(hashlib.sha256(source.encode()).hexdigest() == image['sha256'],
                'Preserve the exact declaration source preimage')
    if name in (OWNER, LOOKUP):
        old = 'using ::teaql::detail::install_saved_dynamic_fields;\n'
        new = old + 'using ::teaql::detail::decode_unchanged_ledger_entity;\n'
    elif name == CATALOG:
        old = ('        "install_saved_dynamic_fields": {\n'
               '          "kind": "FunctionTemplateDecl",\n'
               '          "header": "teaql_runtime/include/teaql/runtime/entity_save.hpp"\n'
               '        },\n')
        new = old + old.replace('install_saved_dynamic_fields', 'decode_unchanged_ledger_entity')
    else:
        old = 'PUBLIC teaql::sql teaql::runtime PRIVATE SQLite3::SQLite3)'
        new = 'PUBLIC teaql::sql teaql::runtime SQLite3::SQLite3)'
    job.require(source.count(old) == 1, 'Require one exact declaration insertion point')
    return source.replace(old, new, 1).encode()


def restore_source(name, body):
    if name not in PATHS:
        return body
    job = load_worker()
    job.require(type(body) is bytes and body == expected_source(name),
                'Only the reviewed build declaration may change: ' + name)
    return predecessor()['files'][name]['source'].encode()


def qualify(previous):
    job = load_worker()
    before = predecessor()
    job.require(previous == before['production_sha256'],
                'Bind every production owner before the module export correction')
    current = dict(previous)
    current[OWNER] = hashlib.sha256(expected_source(OWNER)).hexdigest()
    return current


def validate_additional(name, body, checksum):
    original = restore_source(name, body)
    load_worker().require(hashlib.sha256(original).hexdigest() == checksum,
                          'Preserve the exact preceding module catalog or lookup')
    return hashlib.sha256(body).hexdigest()


def check_current():
    for name in PATHS:
        path = ROOT / name
        load_worker().require(path.is_file() and not path.is_symlink(),
                              'A declaration owner cannot be absent or aliased')
        restore_source(name, path.read_bytes())
    return {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in PATHS}


if __name__ == '__main__':
    print(json.dumps(check_current(), sort_keys=True))
