"""Reject current generated-layout corruption in direct and imported Python modes."""
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile

import generated_library_contract as contract
from run_generator_compiler import ROOT, BASE, load_worker

REFERENCE = BASE / 'm6_native_inheritance_packaged_emission.json'
REFERENCE_SHA256 = '05db2bc9994adeeeb6e8ae49bea5b98b1cad754230230121b8e743c2a375dcbb'
GENERATED = BASE / 'm6_native_inheritance_packaged_cpp'


def require(condition, message):
    if not condition:
        raise ValueError(message)


def controls(module):
    job = load_worker()
    data = REFERENCE.read_bytes()
    require(hashlib.sha256(data).hexdigest() == REFERENCE_SHA256, 'Preserve the source emission receipt')
    receipt = job.strict_json(data)
    module.library_directory(GENERATED, receipt['generated_sources'], current=True)
    rejected = []
    owned = None
    with tempfile.TemporaryDirectory(prefix='teaql_generated_layout_controls_') as temporary:
        owned = Path(temporary)
        for case in ['changed_source', 'bad_file_hash', 'omitted_file', 'old_version', 'wrong_package',
                     'unknown_schema', 'extra_metadata', 'missing_marker', 'missing_guidance',
                     'missing_agents', 'bad_marker_manifest', 'unprotected_headers', 'old_cmake', 'symlink']:
            root = owned / case
            shutil.copytree(GENERATED, root)
            path = root / 'lib/generated_sources.json'
            manifest = job.strict_json(path.read_bytes())
            if case == 'changed_source':
                (root / 'lib/include/cpp_native_metadata/models.hpp').write_text('// altered source\n')
            elif case == 'bad_file_hash':
                manifest['files']['include/cpp_native_metadata/models.hpp'] = '0' * 64
            elif case == 'omitted_file':
                del manifest['files']['include/cpp_native_metadata/models.hpp']
            elif case == 'old_version':
                manifest['runtime_version'] = '0.1.0'
            elif case == 'wrong_package':
                manifest['runtime_package'] = 'unrelated'
            elif case == 'unknown_schema':
                manifest['schema'] += '.unknown'
            elif case == 'extra_metadata':
                manifest['approved_override'] = True
            elif case == 'missing_marker':
                (root / 'lib/.agent-no-read.md').unlink()
                del manifest['files']['.agent-no-read.md']
            elif case == 'missing_guidance':
                (root / 'docs/generated_library_guidance.md').unlink()
            elif case == 'missing_agents':
                (root / 'AGENTS.md').unlink()
            elif case == 'bad_marker_manifest':
                (root / 'context-markers.json').write_text('{}')
            elif case == 'unprotected_headers':
                (root / 'include').mkdir()
            elif case == 'old_cmake':
                cmake = root / 'lib/CMakeLists.txt'
                cmake.write_text(cmake.read_text().replace('0.2.0', '0.1.0'))
                manifest['files']['CMakeLists.txt'] = job.sha(cmake.read_bytes())
            elif case == 'symlink':
                header = root / 'lib/include/cpp_native_metadata/models.hpp'
                header.unlink()
                header.symlink_to(GENERATED / 'lib/include/cpp_native_metadata/models.hpp')
            path.write_text(json.dumps(manifest) + '\n')
            expected = receipt['generated_sources'] if case == 'changed_source' else job.file_manifest(root)
            try:
                module.library_directory(root, expected, current=True)
            except (ValueError, RuntimeError):
                rejected.append(case)
            else:
                raise ValueError('Accepted generated-layout corruption: ' + case)
            shutil.rmtree(root)
    require(not owned.exists(), 'The owned corruption fixtures must be removed')
    return rejected


def main():
    require(not sys.argv[1:], 'The complete controls accept no filtering arguments')
    spec = importlib.util.spec_from_file_location('imported_generated_library_contract', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    direct, external = controls(contract), controls(imported)
    require(direct == external, 'Direct and imported helpers must enforce the same contract')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), corruptions_per_module=len(direct),
                         direct_and_imported=True, owned_directories_removed=True)))


if __name__ == '__main__':
    main()
