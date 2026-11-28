"""Qualify the new Business-ID fixture input and independent public-model oracle."""
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from types import SimpleNamespace

from run_generator_compiler import ROOT, BASE, load_worker
from run_business_id_delivery_workflow import inputs as native_inputs, RUST
from business_id_delivery_oracle import ORIGINAL, CORPUS, observations, validate_values
import run_current_generated_consumer as consumer


def require(value, message):
    if not value:
        raise ValueError(message)


def main():
    job = load_worker()
    oracle = job.strict_json(ORIGINAL.read_bytes())
    values = observations(oracle, RUST.read_bytes())
    corpus = CORPUS.read_bytes()
    fixtures = job.strict_json(corpus)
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
        raise ValueError('A damaged consumer or original record was admitted')

    for mutate in [
        lambda value: value.update(input=value['input'] + ' '),
        lambda value: value['cases'].pop(),
        lambda value: value['cases'].reverse(),
        lambda value: value['definitions'].pop(),
        lambda value: value['constructors'].pop(),
        lambda value: value['cases'][0]['first'].update(ok=1),
        lambda value: value['cases'][0].update(checks=None),
        lambda value: value['cases'][0].update(stored=[]),
    ]:
        changed = copy.deepcopy(values)
        mutate(changed)
        rejected(lambda: validate_values(changed, corpus, fixtures))
    changed = copy.deepcopy(oracle)
    changed['maintainer_probe']['observation']['cases'][0]['first']['ok'] = False
    rejected(lambda: observations(changed, RUST.read_bytes()))
    rejected(lambda: observations(oracle, RUST.read_bytes() + b'\n'))

    with tempfile.TemporaryDirectory(prefix='teaql_remaining_consumers_controls_') as temporary:
        owned = Path(temporary)
        stem = BASE / 'm6_remaining_consumers_business_id_delivery'
        native = SimpleNamespace(generation=Path(str(stem) + '_generation.json'),
            generated=Path(str(stem) + '_cpp'), source_package_binding=Path(str(stem) + '_binding.json'),
            receipt=owned / 'unused.json')
        native_inputs(native)
        args = SimpleNamespace(generation=native.generation, generated=native.generated,
            baseline=BASE / 'm6_remaining_consumers_business_id_native.json',
            namespace='cpp_business_ids_8_2_0', mode='modules', receipt=owned / 'consumer.json',
            input=['TEAQL_GENERATED_BUSINESS_ID_CASES=' + str(CORPUS)], validate_only=True)
        loaded = consumer.inputs(args)
        require(loaded[-1] == {'TEAQL_GENERATED_BUSINESS_ID_CASES': str(CORPUS)},
                'Admit only the exact manifest-bound new fixture input')
        invalids = []
        for fixture in [
            'UNSUPPORTED_INPUT=' + str(CORPUS),
            'TEAQL_GENERATED_BUSINESS_ID_CASES=' + str(ROOT / 'README.md'),
        ]:
            changed = copy.copy(args)
            changed.input = [fixture]
            invalids.append(changed)
        changed = copy.copy(args)
        changed.input = args.input + args.input
        invalids.append(changed)
        changed = copy.copy(args)
        changed.receipt = owned / 'existing.json'
        changed.receipt.write_text('Preserve the prior consumer evidence\n')
        invalids.append(changed)
        prefix = [sys.executable, *(['-O'] if sys.flags.optimize else []),
                  str(ROOT / 'tests/migration_8_2_0/run_current_generated_consumer.py')]

        def command(current):
            result = list(prefix)
            for name in ['generation', 'generated', 'baseline', 'receipt', 'namespace', 'mode']:
                result.extend(['--' + name, str(getattr(current, name))])
            for value in current.input:
                result.extend(['--input', value])
            return result + ['--validate-only']

        valid = subprocess.run(command(args), cwd=ROOT, capture_output=True, text=True, timeout=180)
        require(valid.returncode == 0 and 'no compilation or execution claimed' in valid.stdout,
                'The actual CLI must admit the new fixture without claiming a runtime result')
        native_command = [sys.executable, *(['-O'] if sys.flags.optimize else []),
            str(ROOT / 'tests/migration_8_2_0/run_business_id_delivery_workflow.py'),
            '--generation', str(native.generation), '--generated', str(native.generated),
            '--source-package-binding', str(native.source_package_binding),
            '--receipt', str(native.receipt), '--validate-only']
        native_valid = subprocess.run(native_command, cwd=ROOT, capture_output=True,
                                      text=True, timeout=180)
        require(native_valid.returncode == 0 and 'no C++ execution claimed' in native_valid.stdout,
                'The independent native adapter must also admit valid inputs in this Python mode')
        for changed in invalids:
            rejected(lambda: consumer.inputs(changed))
            result = subprocess.run(command(changed), cwd=ROOT, capture_output=True, text=True, timeout=180)
            require(result.returncode != 0, 'The actual CLI must reject invalid fixture inputs')
        bad_native = copy.copy(native)
        bad_native.receipt = owned / 'existing.json'
        rejected(lambda: native_inputs(bad_native))
        native_invalid_command = list(native_command)
        native_invalid_command[native_invalid_command.index('--receipt') + 1] = str(bad_native.receipt)
        invalid = subprocess.run(native_invalid_command, cwd=ROOT, capture_output=True,
                                 text=True, timeout=180)
        require(invalid.returncode != 0, 'The native adapter must refuse existing output through its actual CLI')
        require(not args.receipt.exists() and not native.receipt.exists()
            and (owned / 'existing.json').read_text() == 'Preserve the prior consumer evidence\n',
            'Validation must preserve existing evidence and create no executed-result receipt')
    require(not owned.exists(), 'Remove only this control invocation\'s fixtures')
    print(json.dumps(dict(complete=True, optimized=bool(sys.flags.optimize),
        imported_invalid=passed, cli_valid=2, cli_invalid=len(invalids) + 1, owned_directory_removed=True)))


if __name__ == '__main__':
    main()
