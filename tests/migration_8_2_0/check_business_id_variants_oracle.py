"""Exercise original bindings and complete native Business-ID comparisons."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import business_id_variants_oracle as gate
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run the complete ordinary/optimized control set')
    spec = importlib.util.spec_from_file_location('imported_business_variants', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(gate.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/business_id_variants_8_2_0_original.rs').read_bytes()
    refused = 0
    positives = 0

    def reject(function):
        nonlocal refused
        try:
            function()
        except (ValueError, RuntimeError, TypeError):
            refused += 1
        else:
            raise ValueError('Altered Business-ID variants evidence was accepted')

    original_kinds = ['complete', 'cleanup', 'model', 'artifact', 'source', 'reference',
        'input', 'typed_count', 'typed_order', 'definition', 'factory', 'loaded', 'tenant',
        'diagnostic', 'profile_count', 'expression_count', 'expression_id', 'callback', 'panic']
    native_kinds = ['input', 'typed_count', 'typed_order', 'factory', 'definition', 'loaded_type',
        'tenant_type', 'value', 'finding', 'profile_order', 'expression_count', 'expression_order',
        'eval', 'unwrap', 'eager', 'lazy', 'callback_type', 'captured', 'current']
    for module in [gate, imported]:
        before = module.canonical(original)
        raw = module.observations(original, original, source)
        expected = module.cpp_observations(original, original, source)
        module.compare(copy.deepcopy(expected), expected)
        positives += 3
        for kind in original_kinds:
            bad = copy.deepcopy(original)
            values = bad['maintainer_probe']['observation']
            first = values['typed'][0]['value']
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'cleanup': bad['owned_directory_removed'] = False
            elif kind == 'model': bad['model_sha256'] = '0' * 64
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'reference': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'input': values['input'] += '\n'
            elif kind == 'typed_count': values['typed'].pop()
            elif kind == 'typed_order': values['typed'].reverse()
            elif kind == 'definition': first['definition']['profile'] = 'daily-sequence'
            elif kind == 'factory': first['factory']['ok'] = 'changed'
            elif kind == 'loaded': first['loaded'] = int(first['loaded'])
            elif kind == 'tenant': first['tenant'] = str(first['tenant'])
            elif kind == 'diagnostic': first['diagnostics'][0][0]['message'] += '!'
            elif kind == 'profile_count': first['diagnostics'].pop()
            elif kind == 'expression_count': values['expression'].pop()
            elif kind == 'expression_id': values['expression'][0]['id'] += '!'
            elif kind == 'callback': values['expression'][0]['value']['before']['callbacks'] = 1
            elif kind == 'panic': values['expression'][0]['value']['before']['eval']['panic'] += '!'
            job.require(module.canonical(bad) != before, 'An original corruption must change bytes')
            reject(lambda: module.observations(bad, bad, source))
        for kind in native_kinds:
            bad = copy.deepcopy(expected)
            first = bad['typed'][0]['value']
            expression = bad['expression'][0]['value']
            if kind == 'input': bad['input'] += '\n'
            elif kind == 'typed_count': bad['typed'].pop()
            elif kind == 'typed_order': bad['typed'].reverse()
            elif kind == 'factory': first['factory']['ok'] += '!'
            elif kind == 'definition': first['definition']['digits'] += 1
            elif kind == 'loaded_type': first['loaded'] = int(first['loaded'])
            elif kind == 'tenant_type': first['tenant'] = str(first['tenant'])
            elif kind == 'value': first['value'] += '!'
            elif kind == 'finding': first['diagnostics'][0][0]['ruleId'] = 'changed'
            elif kind == 'profile_order': first['diagnostics'].reverse()
            elif kind == 'expression_count': bad['expression'].pop()
            elif kind == 'expression_order': bad['expression'].reverse()
            elif kind in ['eval', 'unwrap', 'eager', 'lazy']:
                expression['before'][kind]['panic'] += '!'
            elif kind == 'callback_type': expression['before']['callbacks'] = False
            elif kind == 'captured': expression['captured']['eval']['panic'] += '!'
            elif kind == 'current': expression['current'] = {}
            job.require(module.canonical(bad) != module.canonical(expected),
                        'A native corruption must change bytes')
            reject(lambda: module.compare(bad, expected))
        reject(lambda: module.observations(original, original, source + b'\n'))
        reject(lambda: module.observations(original, original, bytearray(source)))
        mixed = copy.deepcopy(original)
        mixed['configuration'] = {}
        reject(lambda: module.observations(original, mixed, source))
        with tempfile.TemporaryDirectory(prefix='teaql_business_variants_controls_') as directory:
            previous = module.CORPUS
            path = Path(directory) / 'cases.json'
            path.write_bytes(previous.read_bytes() + b'\n')
            try:
                module.CORPUS = path
                reject(lambda: module.inputs())
            finally:
                module.CORPUS = previous
        job.require(not Path(directory).exists(), 'Remove owned control inputs')
        job.require(module.canonical(original) == before
            and raw == original['maintainer_probe']['observation'], 'Never mutate original observations')
    job.require(positives == 6 and refused == 84, 'Complete every direct/imported control')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        positives=positives, corruptions_rejected=refused, typed_cases=1044,
        expression_cases=96, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
