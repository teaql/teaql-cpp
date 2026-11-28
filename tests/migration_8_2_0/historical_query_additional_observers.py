"""Execute the remaining original comparisons blocked by location-sensitive guards."""
import gzip
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
import historical_logging as original
import historical_entity_runtime as audit
import historical_query_read_view as view

NAMES = ['business_id_lookups_rust_parity', 'composed_general_rust_parity',
         'relation_analysis_inputs_rust_parity', 'relation_graph_save_rust_parity']


def main():
    evidence = BASE / 'historical_query_additional_original_observers'
    require(not evidence.exists(), 'Preserve original comparison evidence')
    document = strict_json(gzip.decompress((BASE / 'historical_query_original_native/native/complete_inventory.json.gz').read_bytes()).decode())
    rows = {row['name']: row for row in document['tests']}
    checkout = Path(rows[NAMES[0]]['command'][1]).parents[2]
    require(checkout.is_dir() and original.git(checkout, 'rev-parse', 'HEAD') == original.CPP,
            'The owned original checkout must still be available')
    evidence.mkdir()
    (evidence / 'collector.py').write_bytes(Path(__file__).read_bytes())
    record = {'schema': 'teaql.cpp.historical_query_additional_observers.v1', 'complete': False,
              'cpp_commit': original.CPP, 'runtime_commit': original.RUST,
              'collector_sha256': digest(Path(__file__)), 'steps': [], 'binaries': {},
              'scope': 'Separate actual original comparisons; original full CTest failures remain',
              'whole_stage_complete': False, 'whole_goal_complete': False}
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_historical_query_additional_') as temporary:
            owned = Path(temporary)
            record['owned_directory'] = str(owned)
            directory, overrides = audit.install_auditor(owned, checkout)
            files = {}
            manifest = strict_json((BASE / 'historical_query_original_input_copies/manifest.json').read_text())
            for name, item in manifest['inputs'].items():
                files[name] = {'path': str(ROOT / item['path']), 'sha256': item['sha256']}
            record['read_view'] = view.install(directory, ROOT, files)
            environment = dict(os.environ, **overrides, TEAQL_LOG_ENDPOINT='off')
            for name in NAMES:
                argv = list(rows[name]['command'])
                comparator = Path(argv[1]).relative_to(checkout)
                require((ROOT / comparator).read_bytes() == subprocess.check_output(
                    ['git', 'show', original.CPP + ':' + str(comparator)], cwd=ROOT),
                    'Execute the byte-identical original comparator')
                argv[1] = str(ROOT / comparator)
                binary = Path(argv[argv.index('--cpp') + 1])
                before = digest(binary)
                with (evidence / (name + '.stdout')).open('w') as output, (evidence / (name + '.stderr')).open('w') as error:
                    result = subprocess.run(argv, cwd=checkout / 'build_native_current', env=environment,
                                            stdout=output, stderr=error)
                record['steps'].append({'name': name, 'original_argv': rows[name]['command'], 'argv': argv,
                    'exit_code': result.returncode, 'stdout_sha256': digest(evidence / (name + '.stdout')),
                    'stderr_sha256': digest(evidence / (name + '.stderr'))})
                record['binaries'][binary.name] = {'sha256': before, 'bytes': binary.stat().st_size}
                require(digest(binary) == before, 'The original observer changed during execution')
            record['audited_inputs'] = {}
            for source in sorted(directory.glob('reads_*.json')):
                for name, checksum in strict_json(source.read_text()).items():
                    require(digest(Path(name)) == checksum, 'An original input changed during the supplemental run')
                    record['audited_inputs'][name] = checksum
            record['owned_bytes_removed'] = sum(path.stat().st_size for path in owned.rglob('*') if path.is_file())
        record['owned_directory_removed'] = not owned.exists()
        record['complete'] = record['owned_directory_removed'] and len(record['steps']) == len(NAMES) and all(
            step['exit_code'] == 0 for step in record['steps'])
    finally:
        (evidence / 'report.json').write_text(json.dumps(record, indent=2) + '\n')
    require(record['complete'], 'The separate original comparisons are incomplete')
    print(json.dumps({'original_observers_passed': len(NAMES), 'original_full_run_relabelled': False}))


if __name__ == '__main__':
    main()
