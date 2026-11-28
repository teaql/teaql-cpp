"""Run an owned current compiler probe using prepared, separate Java artifacts."""
import argparse
from contextlib import contextmanager
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
BASE = ROOT / 'measurements/migration/2026_11_23_rust_8_2_0'
PRODUCER = ROOT.parent / 'teaql_code_gen_cpp'
REFERENCE = ROOT / '.reference/teaql_code_gen_4_3_0'
WORKER = PRODUCER / 'scripts/cpp_rust_compiler_job_8_2_0.py'


def load_worker():
    spec = importlib.util.spec_from_file_location('current_generator_compiler', WORKER)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


@contextmanager
def owned_runtime_logs(directory, record):
    """Keep local probe diagnostics inside their invocation-owned output scope."""
    previous = os.environ.get('TEAQL_LOG_ENDPOINT')
    endpoint = directory / 'original_runtime.log'
    os.environ['TEAQL_LOG_ENDPOINT'] = str(endpoint)
    record['runtime_log_destination'] = str(endpoint)
    try:
        yield
    finally:
        try:
            job = load_worker()
            record['runtime_log_artifacts_removed'] = {
                str(path.relative_to(directory)): dict(bytes=path.stat().st_size,
                    sha256=job.sha(path.read_bytes()))
                for path in directory.glob('original_runtime.log*') if path.is_file()}
        finally:
            if previous is None:
                os.environ.pop('TEAQL_LOG_ENDPOINT', None)
            else:
                os.environ['TEAQL_LOG_ENDPOINT'] = previous


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--model', type=Path, required=True)
    parser.add_argument('--receipt', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--through-service', action='store_true')
    parser.add_argument('--scope', choices=['cpp-lib-core', 'cpp-app-console'], default='cpp-lib-core')
    parser.add_argument('--maintainer-probe', type=Path)
    parser.add_argument('--maintainer-private-tests', action='store_true')
    parser.add_argument('--maintainer-sqlite', action='store_true')
    parser.add_argument('--maintainer-log', action='store_true')
    args = parser.parse_args()
    job = load_worker()
    job.require(args.scope == 'cpp-lib-core' or args.through_service,
                'Console generation requires the real configured service entry')
    job.require(not args.maintainer_probe or not args.through_service,
                'Maintainer probes are separate from the public configured service protocol')
    job.require(not args.maintainer_private_tests or (args.maintainer_probe and not args.through_service),
                'Private reference tests require the explicit local maintainer path')
    job.require(not args.maintainer_sqlite or (args.maintainer_probe and not args.through_service
                and not args.maintainer_private_tests),
                'SQLite observers require a separate explicit local maintainer probe')
    job.require(not args.maintainer_log or args.maintainer_sqlite,
                'Log observers require explicit SQLite maintenance mode')
    job.require(not args.model.is_symlink(), 'Use a real model fixture, not a symbolic alias')
    model, receipt, output = [path.resolve() for path in
                             [args.model, args.receipt, args.output]]
    worker_receipt = receipt.with_name(receipt.stem + '_worker.json')
    job.require(model.is_file() and not model.is_symlink(), 'An existing model fixture is required')
    job.require(not receipt.exists() and not worker_receipt.exists()
                and not output.exists() and receipt != output,
                'Preserve previous reports and generated output')
    job.require(receipt.parent.is_dir() and output.parent.is_dir(), 'Existing output parents required')
    started = time.monotonic()
    record = {'schema': 'teaql.cpp.m6_current_compiler_probe.v1', 'complete': False,
              'optimized': bool(sys.flags.optimize), 'model': str(model),
              'model_sha256': job.sha(model.read_bytes()),
              'driver_source': Path(__file__).read_text(), 'steps': [],
              'worker_sha256': job.sha(WORKER.read_bytes()), 'whole_goal_complete': False}
    record['through_service'] = args.through_service
    record['scope'] = args.scope
    if args.maintainer_sqlite:
        record['maintainer_sqlite'] = True
    if args.maintainer_log:
        record['maintainer_log'] = True

    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')

    def run(label, command, cwd=ROOT):
        result = job.run_owned(command, cwd=cwd, env=dict(os.environ), timeout=1800)
        record['steps'].append({'label': label, 'command': list(map(str, command)),
            'cwd': str(cwd), 'exit_code': result.returncode,
            'stdout': result.stdout, 'stderr': result.stderr})
        save()
        print(label, result.returncode, flush=True)
        job.require(result.returncode == 0, 'Terminal command failure: ' + label)
        return result.stdout.strip()

    def classpath(repository, prepared):
        # The shared Maven repository supplies third-party jars only. Each
        # producer's reactor classes take precedence; never mix model artifacts.
        jars = Path(prepared).read_text().strip().split(os.pathsep)
        jars = [path for path in jars if '/io/teaql/codegen-core/' not in path]
        paths = [repository / 'model/target/classes', repository / 'generator/target/classes',
                 *map(Path, jars)]
        job.require(all(path.exists() for path in paths), 'Complete prepared Java classpath required')
        return list(dict.fromkeys(map(str, paths)))

    owned_path = None
    try:
        record['free_bytes_before'] = shutil.disk_usage(ROOT).free
        job.require(record['free_bytes_before'] >= 3 * 1024**3, 'Insufficient owned compiler-probe space')
        with tempfile.TemporaryDirectory(prefix='teaql_current_compiler_8_2_0_') as directory, \
                owned_runtime_logs(Path(directory), record):
            owned = Path(directory)
            owned_path = owned
            record['owned_directory'] = directory
            save()
            original_classes, current_classes = owned / 'original_classes', owned / 'current_classes'
            original_classes.mkdir()
            current_classes.mkdir()
            java = str(Path(shutil.which('java')).resolve())
            javac = str(Path(shutil.which('javac')).resolve())
            original_cp = classpath(REFERENCE, BASE / 'm6_original_generator_classpath.txt')
            current_cp = classpath(PRODUCER, BASE / 'm6_current_generator_classpath.txt')
            model_source = PRODUCER / 'tools/cpp_model_source/CppModelSource.java'
            run('original_bridge_compile', [javac, '-cp', os.pathsep.join(original_cp),
                '-d', str(original_classes), str(model_source),
                str(PRODUCER / 'tools/cpp_reference_model_8_2_0/CppReferenceModel.java')])
            run('current_bridge_compile', [javac, '-cp', os.pathsep.join(current_cp),
                '-d', str(current_classes), str(model_source),
                str(PRODUCER / 'tools/cpp_compiled_model/CppCompiledModel.java')])
            if args.through_service:
                run('service_bridge_compile', [javac, '-cp', os.pathsep.join(current_cp),
                    '-d', str(current_classes),
                    str(PRODUCER / 'tools/cpp_configured_model/CppConfiguredModel.java')])
            original_cp.insert(0, str(original_classes))
            current_cp.insert(0, str(current_classes))
            rustc = str(Path(run('rustc_path', ['rustup', 'which', 'rustc'])).resolve())
            cargo = str(Path(run('cargo_path', ['rustup', 'which', 'cargo'])).resolve())
            sysroot = Path(run('rust_sysroot', [rustc, '--print', 'sysroot'])).resolve()
            compiler_files = {Path(rustc), Path(cargo)}
            compiler_files.update(path.resolve() for path in (sysroot / 'lib').glob('*.so*'))
            compiler_files.update(path.resolve() for path in
                (sysroot / 'lib/rustlib' / job.TARGET / 'lib').rglob('*') if path.is_file())
            lock = dict(host=job.TARGET, target=job.TARGET, rustc=rustc, cargo=cargo,
                sysroot=str(sysroot), rustc_version=run('rustc_version', [rustc, '-vV']),
                cargo_version=run('cargo_version', [cargo, '-V']),
                target_cfg=sorted(run('rust_target_cfg', [rustc, '--print', 'cfg', '--target', job.TARGET]).splitlines()),
                files={str(path.relative_to(sysroot)): job.sha(path.read_bytes()) for path in sorted(compiler_files)})
            job.require(lock['rustc_version'].startswith('rustc 1.97.1 '), 'The current locked Rust compiler is required')
            lock_path = owned / 'toolchain.json'
            lock_path.write_text(json.dumps(lock, indent=2) + '\n')
            linker = str(Path(shutil.which(os.environ.get('CC', 'clang'))).resolve())
            protocol = Path(__file__).with_name('rust_configuration_protocol_8_2_0.py').resolve()
            artifacts = {path: job.artifact_sha(path) for path in
                         sorted({java, *original_cp, *current_cp})}
            config = dict(schema=job.NATIVE_CAPABILITIES,
                reference_generator=dict(repository=str(REFERENCE), command=[java, '-cp', os.pathsep.join(original_cp), 'CppReferenceModel']),
                runtime_reference=dict(repository=str(ROOT / '.reference/teaql_rs_8_2_0')),
                cpp_generator=dict(command=[java, '-cp', os.pathsep.join(current_cp), 'CppCompiledModel']),
                artifacts=artifacts, temporary_root=directory, timeout_seconds=1200,
                toolchain_lock=dict(path=str(lock_path), sha256=job.sha(lock_path.read_bytes())),
                protocol=dict(path=str(protocol), sha256=job.sha(protocol.read_bytes())),
                linker=dict(path=linker, sha256=job.sha(Path(linker).read_bytes())))
            capabilities = owned / 'capabilities.json'
            capabilities.write_text(json.dumps(config, indent=2) + '\n')
            record['toolchain'] = lock
            record['capabilities'] = config
            save()
            if args.through_service:
                jobs = owned / 'service_jobs'
                jobs.mkdir()
                run('configured_service_generation', [java, '-cp', os.pathsep.join(current_cp),
                    'CppConfiguredModel', model, output, Path(sys.executable).resolve(), WORKER,
                    capabilities, jobs, worker_receipt, '1800', args.scope])
                result = job.strict_json(worker_receipt.read_bytes())
                job.require(result['source_format'] == 'source_package',
                            'The real service must pass its authoritative complete source package')
                record['compiler_source_package_sha256'] = result['model_sha256']
            else:
                result = job.generate(model, output, capabilities, worker_receipt,
                                      maintainer_probe=args.maintainer_probe,
                                      maintainer_private_tests=args.maintainer_private_tests,
                                      maintainer_sqlite=args.maintainer_sqlite,
                                      maintainer_log=args.maintainer_log)
            record['worker_result'] = {key: result[key] for key in
                ['complete', 'outcome', 'owned_directory_removed', 'publication_directory_removed']}
            record['generated_sources'] = job.file_manifest(output)
            job.require(result['complete'] and result['outcome'] == 'resolved', 'A complete current generation result is required')
            record['complete'] = True
    except BaseException as error:
        record['error'] = type(error).__name__ + ': ' + str(error)
        if worker_receipt.is_file():
            result = job.strict_json(worker_receipt.read_bytes())
            record['worker_result'] = {key: result[key] for key in
                ['complete', 'outcome', 'owned_directory_removed', 'publication_directory_removed']
                if key in result}
        raise
    finally:
        record['owned_directory_removed'] = owned_path is None or not owned_path.exists()
        record['seconds'] = time.monotonic() - started
        record['free_bytes_after'] = shutil.disk_usage(ROOT).free
        if worker_receipt.is_file():
            record['worker_receipt'] = str(worker_receipt)
            record['worker_receipt_sha256'] = job.sha(worker_receipt.read_bytes())
        save()


if __name__ == '__main__':
    main()
