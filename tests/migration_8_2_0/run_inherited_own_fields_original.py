"""Observe original generated middle/leaf-only updates with exact local sources."""
import hashlib,json,os,shutil,subprocess,tarfile,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
B=ROOT/'measurements/migration/2026_11_23_rust_8_2_0/inherited_own_fields_original'
REF=ROOT/'.reference/teaql_rs_8_2_0'
COMMIT='ebbc6c3ef3f241e4f35f4db997944fe31853cc51'
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()
def require(value,message):
 if not value:raise ValueError(message)
def git(*args):return subprocess.check_output(['git','-C',str(REF),*args],text=True).strip()
def main():
 require(not B.exists(),'Original receipts are immutable')
 require(git('rev-parse','HEAD')==COMMIT and not git('status','--porcelain'),'Exact clean reference required')
 require(bool(os.environ.get('CC')),'Activate pinned compiler')
 names=git('ls-files','*.rs','Cargo.lock','**/Cargo.lock','Cargo.toml','**/Cargo.toml').splitlines()
 hashes={n:sha(REF/n) for n in names};B.mkdir(parents=True)
 fixture=ROOT/'tests/parity/inherited_graph_save_8_2_0_original.rs'
 shutil.copyfile(__file__,B/'runner.py');shutil.copyfile(fixture,B/'observer.rs')
 report={'runtime_commit':COMMIT,'source_sha256':hashes,'fixture_sha256':sha(fixture),'commands':[]}
 owned=None
 try:
  with tempfile.TemporaryDirectory(prefix='teaql_inherited_own_fields_') as temporary:
   owned=Path(temporary);report['owned_directory']=str(owned)
   archive=owned/'source.tar'
   with archive.open('wb') as out:subprocess.run(['git','-C',str(REF),'archive',COMMIT],stdout=out,check=True)
   with tarfile.open(archive) as tar:tar.extractall(owned,filter='data')
   archive.unlink()
   try:
    probe=owned/'probe';(probe/'src').mkdir(parents=True)
    manifest=(owned/'examples/inheritance-save/Cargo.toml').read_text()
    manifest=manifest.replace('path = "lib"','path = "../examples/inheritance-save/lib"').replace('path = "../../teaql-','path = "../teaql-')
    (probe/'Cargo.toml').write_text(manifest)
    shutil.copyfile(owned/'examples/inheritance-save/Cargo.lock',probe/'Cargo.lock')
    shutil.copyfile(fixture,probe/'src/main.rs')
    lock_hash=sha(probe/'Cargo.lock')
    env=dict(os.environ);env.update({'CARGO_TARGET_DIR':str(owned/'target'),'CARGO_INCREMENTAL':'0',
     'CARGO_PROFILE_DEV_DEBUG':'0','CARGO_PROFILE_TEST_DEBUG':'0','CARGO_PROFILE_DEV_DEBUG_ASSERTIONS':'true',
     'CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER':env['CC'],'TEAQL_TELEMETRY_ENABLED':'false',
     'TEAQL_LOG_ENDPOINT':'off','INHERITANCE_MATCHING_SERVICE_CORE_DATABASE_URL':str(owned/'probe.sqlite')})
    report['environment_overrides']={k:v for k,v in env.items() if k.startswith('CARGO_')}
    command=['cargo','run','--manifest-path',str(probe/'Cargo.toml'),'--locked','--offline','-j','4']
    with (B/'original.log').open('w') as out:result=subprocess.run(command,cwd=owned,env=env,stdout=out,stderr=subprocess.STDOUT)
    report['commands'].append({'command':command,'exit_code':result.returncode})
    require(result.returncode==0,'Original own-field observer failed')
    lines=[s.removeprefix('INHERITED_OWN_FIELD_OBSERVATION=') for s in (B/'original.log').read_text().splitlines() if s.startswith('INHERITED_OWN_FIELD_OBSERVATION=')]
    require(len(lines)==1,'One complete original observation required')
    report['observation']=json.loads(lines[0]);report['probe_lock_unchanged']=sha(probe/'Cargo.lock')==lock_hash
    report['exit_code']=0
   finally:
    report['original_sources_unchanged']=all(sha(owned/n)==h for n,h in hashes.items())
    report['disposable_file_bytes']=sum(p.stat().st_size for p in owned.rglob('*') if p.is_file())
 finally:
  report['disposable_outputs_removed']=owned is None or not owned.exists();report['reference_clean']=not git('status','--porcelain')
  report['exit_code']=report.get('exit_code',1);(B/'report.json').write_text(json.dumps(report,indent=2)+'\n')
 require(all(report[k] for k in ['original_sources_unchanged','disposable_outputs_removed','reference_clean','probe_lock_unchanged']),'Original integrity or cleanup failed')
 print(json.dumps(report['observation']))
if __name__=='__main__':main()
