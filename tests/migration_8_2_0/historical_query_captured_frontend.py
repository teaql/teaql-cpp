"""Record original frontend execution, retaining diagnostics before owned cleanup."""
import gzip
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess

from historical_query_inputs import require, strict_json, digest
from historical_inmemory import fixture_closure, validate_junit


def run_command(argv, cwd, log):
    with log.open('w') as output:
        process = subprocess.Popen(argv, cwd=cwd, stdout=output, stderr=subprocess.STDOUT,
                                   start_new_session=True)
        try:
            code = process.wait()
        except BaseException:
            try:
                os.killpg(process.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                process.wait(timeout=15)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid, signal.SIGKILL)
                process.wait()
            raise
    return {'argv': argv, 'exit_code': code, 'log': log.name, 'log_sha256': digest(log)}


def capture_results(build, evidence, report):
    temporary = build / 'Testing/Temporary'
    if temporary.is_dir():
        paths = sorted(path for path in temporary.glob('LastTest.log*') if path.is_file())
        report['captured_command_logs'] = {}
        for path in paths:
            name = 'original_' + path.name
            shutil.copyfile(path, evidence / name)
            report['captured_command_logs'][name] = digest(evidence / name)
        if (evidence / 'original_LastTest.log').is_file():
            report['executed_command_log_sha256'] = digest(evidence / 'original_LastTest.log')
    junit = evidence / 'results.xml'
    if junit.is_file():
        report['junit_sha256'] = digest(junit)


def execute_frontend(checkout, evidence, specification):
    evidence.mkdir()
    preset = specification['preset']
    require(preset in {'native', 'modules_native'}, 'Unknown original frontend')
    build = checkout / ('build_native_current' if preset == 'native' else 'build_modules_native')
    report = {'preset': preset, 'selected_tests': specification['tests'], 'commands': []}

    def run(argv, name):
        step = run_command(argv, checkout, evidence / name)
        report['commands'].append(step)
        require(step['exit_code'] == 0, 'Original frontend command failed; inspect ' + str(evidence / name))

    def inventory(name):
        raw = subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'])
        value = strict_json(raw.decode())
        closure = fixture_closure(value, specification['tests'])
        require(closure == specification['fixture_closure'], 'The complete original fixture closure changed')
        path = evidence / name
        path.write_bytes(gzip.compress(raw, mtime=0))
        return value, digest(path)

    try:
        run(['cmake', '--preset', preset], 'configure.log')
        _, report['prebuild_inventory_sha256'] = inventory('prebuild_inventory.json.gz')
        report['fixture_closure'] = specification['fixture_closure']
        run(['cmake', '--build', '--preset', preset, '--target', *specification['targets'], '-j', '4'], 'build.log')
        value, report['inventory_sha256'] = inventory('complete_inventory.json.gz')
        tests = {row['name']: row for row in value['tests']}
        require(all(tests[name].get('command') for name in specification['fixture_closure']),
                'Every original executable must exist after successful linking')
        report['binaries'] = {}
        for target in specification['targets']:
            binary = build / ('modules' if target.startswith('teaql_module_') else '') / target
            report['binaries'][target] = {'sha256': digest(binary), 'bytes': binary.stat().st_size}
        selection = '^(' + '|'.join(re.escape(name) for name in specification['tests']) + ')$'
        run(['ctest', '--test-dir', str(build), '-R', selection, '--parallel', '4',
             '--output-on-failure', '--output-junit', str(evidence / 'results.xml')], 'tests.log')
        report['executed_tests'] = validate_junit(evidence / 'results.xml', specification['fixture_closure'])
    finally:
        # A failed CTest invocation still owns useful command and outcome evidence.
        # Capture it before deleting reproducible build products on every exit path.
        capture_results(build, evidence, report)
        report['disposable_build_file_bytes'] = sum(path.stat().st_size for path in build.rglob('*')
            if path.is_file() and not path.is_symlink()) if build.is_dir() else 0
        if build.is_dir() and not build.is_symlink():
            shutil.rmtree(build)
        report['build_removed'] = not build.exists()
        (evidence / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    require(report.get('executed_command_log_sha256'), 'Original execution needs an actual command log')
    return report
