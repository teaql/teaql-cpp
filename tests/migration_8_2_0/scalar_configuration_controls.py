"""Exercise builtin acceptance decisions through imported helpers and the CLI."""
import copy
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from types import SimpleNamespace

from run_generator_compiler import ROOT, BASE, load_worker
from run_scalar_configuration_workflow import inputs, RUST
from scalar_configuration_oracle import CORPUS, observations, validate_values, cpp_observations
from scalar_configuration_oracle import READS_ORIGINAL, reads_observations, validate_reads, cpp_reads_observations


def require(value, message):
    if not value:
        raise ValueError(message)


def main():
    job = load_worker()
    original = job.strict_json((BASE / 'm6_scalar_configuration_builtin_shared_original_worker.json').read_bytes())
    raw = observations(original, RUST.read_bytes())
    corpus = CORPUS.read_bytes()
    validate_values(raw, corpus)
    cpp_observations(raw)
    passed = 0

    def rejected(action):
        nonlocal passed
        try:
            action()
        except RuntimeError as error:
            if getattr(error, 'code', None) != 'BINDING_MISMATCH':
                raise
            passed += 1
            return
        except (ValueError, KeyError, TypeError, IndexError, OSError):
            passed += 1
            return
        raise ValueError('A corrupt scalar input was accepted')

    success = next(i for i, row in enumerate(raw['cases']) if row['result']['ok'])
    failure = next(i for i, row in enumerate(raw['cases']) if not row['result']['ok'])
    mutations = [
        lambda value: value.update(input=value['input'] + ' '),
        lambda value: value['cases'].pop(),
        lambda value: value['cases'].reverse(),
        lambda value: value['cases'].append(value['cases'][0]),
        lambda value: value['cases'][0].update(extra=True),
        lambda value: value['cases'][success]['result'].update(ok=1),
        lambda value: value['cases'][success]['result'].update(text='{}'),
        lambda value: value['cases'][success]['result'].update(phase='decode'),
        lambda value: value['cases'][failure]['result'].update(human=None),
        lambda value: value['cases'][failure]['result'].update(wire=None),
        lambda value: value['queries'].pop(),
        lambda value: value['queries'].reverse(),
        lambda value: value['queries'][0].update(selection=''),
        lambda value: value['queries'][0].update(extra=True),
    ]
    for mutate in mutations:
        value = copy.deepcopy(raw)
        mutate(value)
        rejected(lambda: validate_values(value, corpus))
    rejected(lambda: validate_values(raw, corpus + b' '))
    changed = copy.deepcopy(original)
    changed['configuration'][0]['table'] += '_changed'
    rejected(lambda: observations(changed, RUST.read_bytes()))
    rejected(lambda: observations(original, RUST.read_bytes() + b'\n'))
    changed = copy.deepcopy(raw)
    changed['queries'][2]['selection'] = changed['queries'][2]['selection'].replace(
        'method: Some("select_tenant")', 'method: Some("unknown")')
    rejected(lambda: cpp_observations(changed))

    reads_original = job.strict_json(READS_ORIGINAL.read_bytes())
    reads_source = RUST.with_name('scalar_configuration_reads_8_2_0_original.rs').read_bytes()
    reads = reads_observations(reads_original, reads_source)
    cpp_reads_observations(reads)
    good = next(i for i, row in enumerate(reads['cases']) if row['ok'])
    bad = next(i for i, row in enumerate(reads['cases']) if not row['ok'])
    missing = next(i for i, row in enumerate(reads['cases']) if row['ok'] and not row['read']['ok'])
    for mutate in [
        lambda value: value['cases'].pop(),
        lambda value: value['cases'].reverse(),
        lambda value: value['managed'].pop(),
        lambda value: value['cases'][good].update(loaded=1),
        lambda value: value['cases'][good].update(ok=1),
        lambda value: value['cases'][bad].update(error=None),
        lambda value: value['cases'][good].update(findings=None),
        lambda value: value['cases'][missing]['read'].update(human=None),
    ]:
        value = copy.deepcopy(reads)
        mutate(value)
        rejected(lambda: validate_reads(value, corpus))
    changed = copy.deepcopy(reads)
    changed['cases'][missing]['read']['wire']['originalExpression'] = 'unknown'
    rejected(lambda: cpp_reads_observations(changed))
    changed = copy.deepcopy(reads_original)
    changed['maintainer_probe']['observation']['cases'][good]['values']['id'] = 8
    rejected(lambda: reads_observations(changed, reads_source))

    with tempfile.TemporaryDirectory(prefix='teaql_scalar_configuration_controls_') as temporary:
        owned = Path(temporary)
        stem = BASE / 'm6_scalar_configuration_builtin_shared'
        args = SimpleNamespace(generation=Path(str(stem) + '_generation.json'),
            generated=Path(str(stem) + '_cpp'), oracle=Path(str(stem) + '_original_worker.json'),
            source_package_binding=Path(str(stem) + '_source_binding.json'),
            receipt=owned / 'unused.json', metadata=False)
        inputs(args)
        prefix = [sys.executable, *(['-O'] if sys.flags.optimize else []),
                  str(ROOT / 'tests/migration_8_2_0/run_scalar_configuration_workflow.py')]

        def command(current):
            result = list(prefix)
            for name in ['generation', 'generated', 'oracle', 'source_package_binding', 'receipt']:
                result.extend(['--' + name.replace('_', '-'), str(getattr(current, name))])
            return result + ['--validate-only']

        valid = subprocess.run(command(args), cwd=ROOT, capture_output=True, text=True, timeout=180)
        require(valid.returncode == 0 and 'no C++ execution claimed' in valid.stdout,
                'The actual CLI must admit the valid original without claiming execution')
        read_args = copy.copy(args)
        read_args.oracle = READS_ORIGINAL
        read_args.source_package_binding = BASE / 'm6_scalar_configuration_reads_source_binding.json'
        read_args.reads = True
        inputs(read_args)
        read_valid = subprocess.run(command(read_args) + ['--reads'], cwd=ROOT,
                                    capture_output=True, text=True, timeout=180)
        require(read_valid.returncode == 0 and 'no C++ execution claimed' in read_valid.stdout,
                'The actual CLI must also admit the valid E/Checker original')
        invalids = []
        for name, mutation in [
            ('generation', lambda value: value.update(complete=False)),
            ('oracle', lambda value: value['maintainer_probe']['observation']['cases'].pop()),
            ('source_package_binding', lambda value: value.update(semantic_result_normalization=True)),
        ]:
            current = copy.copy(args)
            path = owned / (name + '.json')
            value = job.strict_json(getattr(args, name).read_bytes())
            mutation(value)
            path.write_text(json.dumps(value) + '\n')
            setattr(current, name, path)
            invalids.append(current)
        current = copy.copy(args)
        current.receipt = owned / 'existing.json'
        current.receipt.write_text('Preserve this earlier result\n')
        invalids.append(current)
        current = copy.copy(args)
        current.generated = owned / 'corrupt_sdk'
        shutil.copytree(args.generated, current.generated)
        header = current.generated / 'lib/include/cpp_scalar_configuration_8_2_0.hpp'
        header.write_text(header.read_text() + '\n// Altered negative-control source\n')
        invalids.append(current)
        for current in invalids:
            rejected(lambda: inputs(current))
            invalid = subprocess.run(command(current), cwd=ROOT, capture_output=True, text=True, timeout=180)
            require(invalid.returncode != 0, 'The actual CLI must reject corrupt input')
        require((owned / 'existing.json').read_text() == 'Preserve this earlier result\n'
            and not args.receipt.exists(), 'Validation must not overwrite or manufacture execution evidence')
    require(not owned.exists(), 'Remove only the owned control fixtures')
    print(json.dumps(dict(complete=True, optimized=bool(sys.flags.optimize),
        imported_invalid=passed, cli_valid=2, cli_invalid=len(invalids),
        owned_directory_removed=True)))


if __name__ == '__main__':
    main()
