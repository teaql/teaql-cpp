"""Compile complete unchanged locked Core and complete original private key methods."""
import gzip
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile

import query_provenance_contract as c


def segment(source, begin, end):
    c.require(source.count(begin) == 1 and source.count(end) == 1, 'Ambiguous original component boundary')
    start = source.index(begin)
    finish = source.index(end)
    c.require(finish > start, 'Reversed original component boundary')
    return source[start:finish]


def main():
    destination = c.ORIGINAL
    c.require(not destination.exists(), 'Original evidence must be immutable')
    c.require(bool(os.environ.get('CC')), 'Activate the pinned toolchain first')
    reference = c.ROOT / '.reference/teaql_rs_8_2_0'
    def git(*args):
        return subprocess.check_output(['git', '-C', str(reference), *args], text=True).strip()
    c.require(git('rev-parse','HEAD') == c.COMMIT and not git('status','--porcelain'), 'Exact clean source required')
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    hashes = c.reference_hashes()
    destination.mkdir(parents=True)
    for path in [Path(__file__), Path(c.__file__), c.CORPUS, c.FIXTURE]:
        shutil.copyfile(path, destination / path.name)
    report = {'schema':'teaql.cpp.query_provenance_original.v1', 'runtime_commit':c.COMMIT,
        'source_sha256':hashes, 'fixture_sha256':c.digest(c.FIXTURE), 'corpus_sha256':c.digest(c.CORPUS),
        'runner_sha256':c.digest(Path(__file__)), 'contract_sha256':c.digest(Path(c.__file__)),
        'commands':[], 'initial_free_bytes':shutil.disk_usage(c.ROOT).free, 'exit_code':1,
        'boundary':'Public Core diagnostics/navigation plus complete original private key methods; KeyRepo supplies only user/root identity, not a provider or a replacement algorithm'}
    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_query_provenance_original_') as temporary:
            owned = Path(temporary)
            report['owned_directory'] = str(owned)
            archive = owned / 'source.tar'
            with archive.open('wb') as output:
                subprocess.run(['git','-C',str(reference),'archive',c.COMMIT],stdout=output,check=True)
            with tarfile.open(archive) as source:
                source.extractall(owned,filter='data')
            archive.unlink()
            try:
                probe = owned / 'probe'
                (probe / 'src').mkdir(parents=True)
                manifest = (owned / 'examples/inheritance-save/Cargo.toml').read_text()
                manifest = manifest.replace('path = "lib"','path = "../examples/inheritance-save/lib"')
                manifest = manifest.replace('path = "../../teaql-','path = "../teaql-')
                manifest = manifest.replace('[dependencies]\n','[dependencies]\nteaql-core = { path = "../teaql-core" }\n')
                (probe / 'Cargo.toml').write_text(manifest)
                original_lock = (owned / 'examples/inheritance-save/Cargo.lock').read_text()
                packages = list(re.finditer(r'(?ms)^\[\[package\]\]\nname = "inheritance-save-example"\n.*?(?=^\[\[package\]\]|\Z)',original_lock))
                c.require(len(packages) == 1,'Original standalone package boundary differs')
                old = packages[0].group()
                new = old if ' "teaql-core",' in old else old.replace('dependencies = [\n','dependencies = [\n "teaql-core",\n')
                (probe / 'Cargo.lock').write_text(original_lock[:packages[0].start()] + new + original_lock[packages[0].end():])
                shutil.copyfile(c.FIXTURE,probe / 'src/observer.rs')
                (probe / 'src/main.rs').write_text('mod observer;\nfn main() { observer::main(); }\n')
                helpers = (owned / 'teaql-runtime/src/data_service/helpers.rs').read_text()
                resolved = (owned / 'teaql-runtime/src/data_service/resolved.rs').read_text()
                complete_keys = segment(helpers,'pub(super) fn aggregation_cache_key(', 'pub(super) fn ensure_projection(')
                complete_keys += '\nimpl KeyRepo {\n' + segment(resolved,'    fn continuous_page_query_key(',
                    '    async fn prepare_id_set_page(') + '\n}\n'
                (probe / 'src/original_query_keys.rs').write_text(complete_keys)
                for name in ['Cargo.toml','Cargo.lock','src/main.rs','src/observer.rs','src/original_query_keys.rs']:
                    (destination / (Path(name).name + '.gz')).write_bytes(gzip.compress((probe/name).read_bytes(),mtime=0))
                report['probe_inputs_sha256'] = {name:c.digest(probe/name) for name in
                    ['Cargo.toml','Cargo.lock','src/main.rs','src/observer.rs','src/original_query_keys.rs']}
                lock_hash = c.digest(probe/'Cargo.lock')
                environment = dict(os.environ)
                environment.update({'CARGO_TARGET_DIR':str(owned/'target'),'CARGO_INCREMENTAL':'0',
                    'CARGO_PROFILE_DEV_DEBUG':'0','CARGO_PROFILE_DEV_DEBUG_ASSERTIONS':'true',
                    'CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER':environment['CC'],
                    'TEAQL_LOG_ENDPOINT':'off','TEAQL_TELEMETRY_ENABLED':'false'})
                report['environment_overrides'] = {k:v for k,v in environment.items() if k.startswith('CARGO_')}
                command = ['cargo','build','--manifest-path',str(probe/'Cargo.toml'),'--locked','--offline','-j','4']
                with (destination/'build.log').open('w') as output:
                    result = subprocess.run(command,cwd=owned,env=environment,stdout=output,stderr=subprocess.STDOUT)
                report['commands'].append({'command':command,'exit_code':result.returncode})
                c.require(result.returncode == 0,'Original query observer build failed')
                binary = owned/'target/debug/inheritance-save-example'
                report['binary_sha256'] = c.digest(binary)
                report['probe_lock_unchanged'] = lock_hash == c.digest(probe/'Cargo.lock')
                c.require(report['probe_lock_unchanged'],'Original standalone resolution changed')
                command = [str(binary)]
                result = subprocess.run(command,cwd=owned,env=environment,text=True,capture_output=True,
                    input=''.join(json.dumps(case)+'\n' for case in cases),timeout=180)
                report['commands'].append({'command':command,'exit_code':result.returncode})
                (destination/'stdout.ndjson.gz').write_bytes(gzip.compress(result.stdout.encode(),mtime=0))
                (destination/'stderr.log').write_text(result.stderr)
                c.require(result.returncode == 0 and not result.stderr,'Original query observer execution failed')
                rows = c.validate_results([c.strict_json(line) for line in result.stdout.splitlines()],cases)
                (destination/'observations.json.gz').write_bytes(gzip.compress((json.dumps(rows,indent=2)+'\n').encode(),mtime=0))
                report.update(exit_code=0,case_count=len(rows),observations_sha256=c.digest(destination/'observations.json.gz'))
            finally:
                report['original_inputs_unchanged'] = all(c.digest(owned/name)==value for name,value in hashes.items())
                report['disposable_file_bytes'] = sum(path.stat().st_size for path in owned.rglob('*') if path.is_file())
    finally:
        report['disposable_outputs_removed'] = owned is None or not owned.exists()
        report['reference_still_clean'] = not git('status','--porcelain')
        report['final_free_bytes'] = shutil.disk_usage(c.ROOT).free
        (destination/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    c.require(all(report.get(key) is True for key in ['original_inputs_unchanged','probe_lock_unchanged',
        'disposable_outputs_removed','reference_still_clean']),'Original source or cleanup failed')
    print(json.dumps({key:report[key] for key in ['case_count','disposable_file_bytes','exit_code']}))


if __name__ == '__main__':
    main()
