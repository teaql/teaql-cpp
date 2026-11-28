"""Exercise the collector's actual command cancellation and conditional cleanup code."""
import ast
import copy
import ctypes
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import time

from historical_query_inputs import ROOT, require, digest

SOURCE = ROOT / 'tests/migration_8_2_0/historical_query_profile_dependency_replay.py'


def extract():
    tree = ast.parse(SOURCE.read_text())
    functions = [node for node in ast.walk(tree) if isinstance(node, ast.FunctionDef) and node.name == 'run']
    cleanup = [node.finalbody for node in ast.walk(tree) if isinstance(node, ast.Try) and node.finalbody
        and isinstance(node.finalbody[0], ast.If)
        and ast.unparse(node.finalbody[0].test) == 'not checkout.exists()']
    require(len(functions) == len(cleanup) == 1, 'Exercise the exact actual collector helpers')
    function = ast.FunctionDef(name='cleanup', args=ast.arguments(posonlyargs=[], args=[], kwonlyargs=[],
        kw_defaults=[], defaults=[]), body=copy.deepcopy(cleanup[0]), decorator_list=[])
    module = ast.Module(body=[copy.deepcopy(functions[0]), function], type_ignores=[])
    ast.fix_missing_locations(module)
    return compile(module, str(SOURCE), 'exec')


def main():
    # This isolated control becomes the reaper only for its own deliberately
    # interrupted compiler stand-in and its child.
    require(ctypes.CDLL(None).prctl(36, 1, 0, 0, 0) == 0, 'Own the interruption-control descendants')
    source_sha256 = digest(SOURCE)
    code = extract()
    with tempfile.TemporaryDirectory(prefix='teaql_profile_lifecycle_controls_') as temporary:
        directory = Path(temporary)
        evidence = directory / 'evidence'
        evidence.mkdir()
        record = {'commands': []}
        namespace = dict(checkout=directory, attached=True, ROOT=directory, evidence=evidence,
            record=record, subprocess=subprocess, os=os, signal=signal, require=require, digest=digest,
            shutil=shutil, json=json)
        exec(code, namespace)
        namespace['run']([sys.executable, '-c', 'print("complete")'], 'success')
        require(record['commands'][-1]['exit_code'] == 0 and (evidence / 'success.log').read_text() == 'complete\n',
                'A successful command must finish before output use')
        try:
            namespace['run']([sys.executable, '-c', 'raise SystemExit(9)'], 'failure')
        except ValueError:
            pass
        else:
            raise ValueError('A failed owned command was accepted')
        require(record['commands'][-1]['exit_code'] == 9, 'Keep the actual failed exit status')
        marker = directory / 'processes.json'
        real_popen = subprocess.Popen
        descendants = []

        class Interrupted:
            def __init__(self, *args, **kwargs):
                self.process = real_popen(*args, **kwargs)
                self.pid = self.process.pid
                self.first = True

            def wait(self, *args, **kwargs):
                if self.first:
                    self.first = False
                    deadline = time.monotonic() + 10
                    while not marker.exists() and time.monotonic() < deadline:
                        time.sleep(0.01)
                    require(marker.exists(), 'The owned cancellation stand-in did not start')
                    descendants.extend(json.loads(marker.read_text()))
                    raise KeyboardInterrupt()
                return self.process.wait(*args, **kwargs)

        class Processes:
            Popen = Interrupted
            TimeoutExpired = subprocess.TimeoutExpired
            STDOUT = subprocess.STDOUT

        independent = real_popen([sys.executable, '-c', 'import time;time.sleep(60)'], start_new_session=True)
        namespace['subprocess'] = Processes
        body = ('import json,os,subprocess,sys,time; from pathlib import Path; '
                'child=subprocess.Popen([sys.executable,"-c","import time;time.sleep(60)"]); '
                'Path(sys.argv[1]).write_text(json.dumps([os.getpid(),child.pid])); time.sleep(60)')
        try:
            try:
                namespace['run']([sys.executable, '-c', body, str(marker)], 'interrupted')
            except KeyboardInterrupt:
                pass
            else:
                raise ValueError('The actual collector swallowed interruption')
            require(len(descendants) == 2 and independent.poll() is None,
                    'Cancellation affected an unrelated owned control or missed its descendants')
            child, status = os.waitpid(descendants[1], 0)
            require(child == descendants[1] and os.WIFSIGNALED(status)
                    and os.WTERMSIG(status) == signal.SIGTERM
                    and not Path('/proc', str(descendants[0])).exists(),
                    'The actual owned command group must terminate and be reaped before cleanup')
        finally:
            independent.terminate()
            independent.wait()
        for dirty in [False, True]:
            owned = directory / ('dirty' if dirty else 'clean')
            owned.mkdir()
            checkout = owned / 'checkpoint'
            if dirty:
                checkout.mkdir()
                (checkout / 'uncommitted.txt').write_text('preserve')
            namespace.update(owned=owned, checkout=checkout, record={})
            namespace['cleanup']()
            require(owned.exists() is dirty and namespace['record']['owned_directory_removed'] is (not dirty),
                    'Unexpected original source must prevent owned-directory cleanup')
            if dirty:
                require((checkout / 'uncommitted.txt').read_text() == 'preserve'
                        and namespace['record'].get('retained_reason'), 'Preserve the actual unexpected source')
    require(not directory.exists() and digest(SOURCE) == source_sha256,
            'Owned control artifacts remain or the tested collector changed')
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'source_sha256': source_sha256,
        'actual_command_and_cleanup_ast_executed': True, 'success_and_failure_status_preserved': True,
        'owned_command_group_cancelled_and_reaped': True, 'independent_process_untouched': True,
        'unexpected_source_retained': True, 'owned_control_outputs_removed': True}))


if __name__ == '__main__':
    main()
