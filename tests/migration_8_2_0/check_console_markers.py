"""Exercise the generated marker tool without modifying its retained workspace."""
import argparse
import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def require(condition, message):
    if not condition:
        raise ValueError(message)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--workspace', type=Path, required=True)
    args = parser.parse_args()
    workspace = args.workspace.resolve()
    manifest_bytes = (workspace / 'context-markers.json').read_bytes()
    tool = workspace / 'tools/context_markers.py'
    python_flags = ['-O'] if sys.flags.optimize else []
    spec = importlib.util.spec_from_file_location('generated_context_markers', tool)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    rejected = []
    owned = None
    with tempfile.TemporaryDirectory(prefix='teaql_console_marker_controls_') as directory:
        owned = Path(directory)
        target = owned / 'cpp_lib_core/lib/.agent-no-read.md'
        target.parent.mkdir(parents=True)
        guidance = owned / 'cpp_lib_core/docs/generated_library_guidance.md'
        guidance.parent.mkdir()
        guidance.write_bytes((workspace / 'cpp_lib_core/docs/generated_library_guidance.md').read_bytes())
        manifest = owned / 'context-markers.json'
        manifest.write_bytes(manifest_bytes)
        owned_tool = owned / 'tools/context_markers.py'
        owned_tool.parent.mkdir()
        owned_tool.write_bytes(tool.read_bytes())
        expected = json.loads(manifest_bytes)['markers'][0]['content'].encode()
        for action in [False, True]:
            module.synchronize(owned, check=action)
        require(target.read_bytes() == expected, 'The real generated tool must restore its marker')
        target.unlink()
        cli_failure = subprocess.run([sys.executable, *python_flags, '-B', str(owned_tool), '--check'],
                                     capture_output=True, text=True, timeout=20)
        require(cli_failure.returncode != 0 and 'Restore the generated implementation marker' in cli_failure.stderr,
                'The actual generated CLI must reject a missing marker in the selected Python mode')
        try:
            module.synchronize(owned, check=True)
        except ValueError:
            rejected.append('missing_marker')
        else:
            raise ValueError('Missing marker was accepted')
        module.synchronize(owned, check=False)
        initial = json.loads(manifest_bytes)
        for case in ['unknown_schema', 'extra_root', 'empty_markers', 'coerced_markers', 'extra_field',
                     'application_directory', 'traversal', 'wrong_marker', 'unreadable_guidance',
                     'wrong_content', 'coerced_content', 'duplicate_key']:
            data = copy.deepcopy(initial)
            marker = data['markers'][0]
            if case == 'unknown_schema':
                data['schema'] += '.unknown'
            elif case == 'extra_root':
                data['approved'] = True
            elif case == 'empty_markers':
                data['markers'] = []
            elif case == 'coerced_markers':
                data['markers'] = True
            elif case == 'extra_field':
                marker['approved'] = True
            elif case == 'application_directory':
                marker['directory'] = 'cpp_app_console/src'
            elif case == 'traversal':
                marker['directory'] = '../cpp_lib_core/lib'
            elif case == 'wrong_marker':
                marker['marker'] = 'AGENTS.md'
            elif case == 'unreadable_guidance':
                marker['guidance'] = 'cpp_lib_core/lib/internal.md'
            elif case == 'wrong_content':
                marker['content'] = 'unrelated'
            elif case == 'coerced_content':
                marker['content'] = 1
            text = json.dumps(data)
            if case == 'duplicate_key':
                text = text[:-1] + ',"schema":"teaql.cpp.workspace_markers.v1"}'
            manifest.write_text(text)
            try:
                module.synchronize(owned, check=False)
            except ValueError:
                rejected.append(case)
            else:
                raise ValueError('Accepted generated marker corruption: ' + case)
            require(target.read_bytes() == expected, 'Invalid manifests must not rewrite the marker')
        manifest.write_bytes(manifest_bytes)
        target.unlink()
        target.symlink_to(workspace / 'cpp_lib_core/lib/.agent-no-read.md')
        try:
            module.synchronize(owned, check=False)
        except ValueError:
            rejected.append('symlink')
        else:
            raise ValueError('A symbolic marker alias was accepted')
        target.unlink()
        module.synchronize(owned, check=False)
        module.synchronize(owned, check=True)
    require(not owned.exists(), 'Remove owned marker-control output')
    require((workspace / 'context-markers.json').read_bytes() == manifest_bytes, 'Preserve the retained workspace')
    result = subprocess.run([sys.executable, *python_flags, '-B', str(tool), '--check'],
                            capture_output=True, text=True, timeout=20)
    require(result.returncode == 0, 'The generated CLI must check the actual workspace')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), imported_corruptions=len(rejected),
                         actual_generated_cli_checked=True, generated_cli_optimized=bool(sys.flags.optimize),
                         generated_cli_missing_marker_rejected=True, owned_directory_removed=True)))


if __name__ == '__main__':
    main()
