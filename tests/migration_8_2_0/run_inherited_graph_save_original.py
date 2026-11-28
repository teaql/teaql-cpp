#!/usr/bin/env python3
"""Run the unmodified generated inheritance lifecycle and recovery-list examples."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile

ROOT=Path(__file__).resolve().parents[2]
COMMIT='ebbc6c3ef3f241e4f35f4db997944fe31853cc51'


def require(condition,message):
    if not condition:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report-directory',type=Path,required=True)
    args=parser.parse_args();destination=args.report_directory.resolve()
    require(not destination.exists(),'Original receipts are immutable')
    require(bool(os.environ.get('CC')),'Activate the pinned toolchain first')
    reference=ROOT/'.reference/teaql_rs_8_2_0'
    def git(*args):
        return subprocess.check_output(['git','-C',str(reference),*args],text=True).strip()
    require(git('rev-parse','HEAD')==COMMIT and not git('status','--porcelain'),'The exact clean Rust reference is required')
    source_names=git('ls-files','*.rs','Cargo.lock','**/Cargo.lock','Cargo.toml','**/Cargo.toml').splitlines()
    hashes={name:digest(reference/name) for name in source_names}
    destination.mkdir(parents=True)
    shutil.copyfile(__file__,destination/'runner.py')
    report={'schema':'teaql.cpp.inherited_graph_save_original.v1','runtime_commit':COMMIT,
            'source_sha256':hashes,'commands':[],'original_tests_passed':0,'initial_free_bytes':shutil.disk_usage(ROOT).free}
    owned=None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_inherited_graph_save_original_') as temporary:
            owned=Path(temporary);report['owned_directory']=str(owned)
            archive=owned/'source.tar'
            with archive.open('wb') as output:
                subprocess.run(['git','-C',str(reference),'archive',COMMIT],stdout=output,check=True)
            with tarfile.open(archive) as source:
                source.extractall(owned,filter='data')
            archive.unlink()
            try:
                environment=dict(os.environ)
                environment.update({'CARGO_TARGET_DIR':str(owned/'target'),'CARGO_INCREMENTAL':'0',
                    'CARGO_PROFILE_DEV_DEBUG':'0','CARGO_PROFILE_TEST_DEBUG':'0',
                    'CARGO_PROFILE_DEV_DEBUG_ASSERTIONS':'true','CARGO_PROFILE_TEST_DEBUG_ASSERTIONS':'true',
                    'CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER':environment['CC'],
                    'TEAQL_TELEMETRY_ENABLED':'false','TEAQL_LOG_ENDPOINT':'off'})
                report['cargo_environment']={k:v for k,v in environment.items() if k.startswith('CARGO_')}
                command=['cargo','test','--manifest-path','examples/inheritance-save/Cargo.toml',
                         '--test','lifecycle','--test','recovery_list','--locked','--offline','-j','4','--','--nocapture']
                log=destination/'original.log'
                with log.open('w') as output:
                    completed=subprocess.run(command,cwd=owned,env=environment,stdout=output,stderr=subprocess.STDOUT)
                report['commands'].append({'command':command,'exit_code':completed.returncode,'log':log.name,'log_sha256':digest(log)})
                require(completed.returncode==0,'Original inherited graph Save failed; inspect '+str(log))
                counts=re.findall(r'test result: ok\. (\d+) passed; 0 failed; 0 ignored',log.read_text())
                require(counts==['1','1'],'The exact original lifecycle and recovery-list selections are required')
                report['original_tests_passed']=2
                report['original_lifecycle_rounds']=2
                report['source_defined_lifecycle_cases_per_round']=15
                report['original_source_unchanged']=all(digest(owned/name)==value for name,value in hashes.items())
                require(report['original_source_unchanged'],'The original source/lock/manifests changed')
                report['exit_code']=0
            finally:
                report['disposable_file_bytes']=sum(p.stat().st_size for p in owned.rglob('*') if p.is_file())
                report['original_source_unchanged']=all(digest(owned/name)==value for name,value in hashes.items())
    finally:
        report['owned_outputs_removed']=owned is None or not owned.exists()
        report['reference_clean']=not git('status','--porcelain')
        report['exit_code']=report.get('exit_code',1)
        report['final_free_bytes']=shutil.disk_usage(ROOT).free
        (destination/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    require(report['owned_outputs_removed'] and report['reference_clean'],'Original cleanup or reference integrity failed')
    print(json.dumps({k:report[k] for k in ['exit_code','original_tests_passed','disposable_file_bytes']}))


if __name__=='__main__':
    main()
