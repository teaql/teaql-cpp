"""Qualify source admission and SQLite acceptance through CLI/imported controls."""
import copy
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from types import SimpleNamespace

from run_generator_compiler import ROOT, BASE, load_worker
from run_scalar_sqlite_workflow import inputs as workflow_inputs, RUST
from build_scalar_sqlite_corpus import validate_fixture
from derive_scalar_sqlite_admitted import derive
from scalar_sqlite_oracle import ORIGINAL, CORPUS, RAW_CORPUS, observations, validate_values, cpp_observations


def require(value, message):
    if not value:
        raise ValueError(message)


def main():
    job = load_worker()
    corpus = CORPUS.read_bytes()
    fixtures = job.strict_json(corpus)
    proposed = job.strict_json(RAW_CORPUS.read_bytes())
    failure = job.strict_json((BASE / 'm6_scalar_sqlite_original_worker.json').read_bytes())
    oracle = job.strict_json(ORIGINAL.read_bytes())
    values = observations(oracle, RUST.read_bytes())
    cpp_observations(values)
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
        raise ValueError('A corrupted SQLite source or acceptance input was admitted')

    changed = copy.deepcopy(proposed)
    changed['rows'][0][1] = True
    rejected(lambda: validate_fixture(changed))
    changed = copy.deepcopy(proposed)
    changed['cases'].pop()
    rejected(lambda: derive(changed, failure))
    changed = copy.deepcopy(failure)
    changed['complete'] = True
    rejected(lambda: derive(proposed, changed))
    changed = copy.deepcopy(failure)
    step = next(row for row in changed['steps'] if row['label'] == 'maintainer_probe_compile')
    step['stderr'] = step['stderr'].replace('with_large_text_containing', 'unknown_method')
    rejected(lambda: derive(proposed, changed))
    changed = copy.deepcopy(oracle)
    changed['maintainer_probe']['observation']['cases'].pop()
    rejected(lambda: observations(changed, RUST.read_bytes()))
    rejected(lambda: observations(oracle, RUST.read_bytes() + b'\n'))
    good = next(i for i, row in enumerate(values['cases']) if row['rows'])
    bad = next(i for i, row in enumerate(values['cases']) if row['error'])
    for mutate in [
        lambda value: value.update(input=value['input'] + ' '),
        lambda value: value['cases'].pop(),
        lambda value: value['cases'].reverse(),
        lambda value: value['cases'][0].update(readStatements=False),
        lambda value: value['cases'][0].update(readStatements=1),
        lambda value: value['cases'][0]['metadata'].pop(),
        lambda value: value['cases'][0]['metadata'][0].update(sql='SELECT invented'),
        lambda value: value['cases'][0]['logs'][0].update(comment=''),
        lambda value: value['cases'][0]['logs'][0].update(params=[False]),
        lambda value: value['cases'][bad].update(error=None),
        lambda value: value['cases'][good]['rows'][0].update(loaded=1),
        lambda value: value['cases'][good]['rows'][0].update(values=None),
        lambda value: value['cases'][good]['rows'][0]['json'].update(text='{}'),
        lambda value: value['cases'][good]['rows'].pop(),
    ]:
        changed = copy.deepcopy(values)
        mutate(changed)
        rejected(lambda: validate_values(changed, corpus, fixtures))
    changed = copy.deepcopy(values)
    changed['cases'][0]['rows'][0]['read']['wire']['originalExpression'] = 'unknown'
    rejected(lambda: cpp_observations(changed))

    with tempfile.TemporaryDirectory(prefix='teaql_scalar_sqlite_controls_') as temporary:
        owned = Path(temporary)
        args = SimpleNamespace(generation=BASE / 'm6_scalar_sqlite_generation.json',
            generated=BASE / 'm6_scalar_sqlite_cpp', oracle=ORIGINAL,
            source_package_binding=BASE / 'm6_scalar_sqlite_source_binding.json',
            receipt=owned / 'unused.json')
        workflow_inputs(args)
        prefix = [sys.executable, *(['-O'] if sys.flags.optimize else []),
                  str(ROOT / 'tests/migration_8_2_0/run_scalar_sqlite_workflow.py')]

        def command(current):
            result = list(prefix)
            for name in ['generation', 'generated', 'oracle', 'source_package_binding', 'receipt']:
                result.extend(['--' + name.replace('_', '-'), str(getattr(current, name))])
            return result + ['--validate-only']

        result = subprocess.run(command(args), cwd=ROOT, text=True, capture_output=True, timeout=180)
        require(result.returncode == 0 and 'no C++ execution claimed' in result.stdout,
                'The actual CLI must admit the complete original without claiming execution')
        invalids = []
        for name, mutate in [
            ('generation', lambda value: value.update(complete=False)),
            ('oracle', lambda value: value['maintainer_probe']['observation']['cases'].pop()),
            ('source_package_binding', lambda value: value.update(semantic_result_normalization=True)),
        ]:
            current = copy.copy(args)
            path = owned / (name + '.json')
            value = job.strict_json(getattr(args, name).read_bytes())
            mutate(value)
            path.write_text(json.dumps(value) + '\n')
            setattr(current, name, path)
            invalids.append(current)
        current = copy.copy(args)
        current.receipt = owned / 'existing.json'
        current.receipt.write_text('Keep the earlier SQLite result\n')
        invalids.append(current)
        current = copy.copy(args)
        current.generated = owned / 'corrupt_sdk'
        shutil.copytree(args.generated, current.generated)
        header = current.generated / 'lib/include/cpp_scalar_configuration_8_2_0.hpp'
        header.write_text(header.read_text() + '\n// Corrupt source control\n')
        invalids.append(current)
        for current in invalids:
            rejected(lambda: workflow_inputs(current))
            result = subprocess.run(command(current), cwd=ROOT, text=True, capture_output=True, timeout=180)
            require(result.returncode != 0, 'The actual CLI must refuse the corrupted input')
        require(not args.receipt.exists()
            and (owned / 'existing.json').read_text() == 'Keep the earlier SQLite result\n',
            'Validation must not replace or manufacture execution evidence')
    require(not owned.exists(), 'Remove only this invocation\'s owned fixtures')
    print(json.dumps(dict(complete=True, optimized=bool(sys.flags.optimize),
        imported_invalid=passed, cli_valid=1, cli_invalid=len(invalids), owned_directory_removed=True)))


if __name__ == '__main__':
    main()
