"""Check complete typed lookup records and actual inherited compiler refusal."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import business_id_lookups_oracle as gate
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every ordinary/optimized lookup control')
    spec = importlib.util.spec_from_file_location('imported_lookup_gate', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(gate.ORIGINAL.read_bytes())
    refusal = job.strict_json(gate.REFUSAL.read_bytes())
    source = (ROOT / 'tests/parity/business_id_lookups_8_2_0_original.rs').read_bytes()
    positives = rejected = 0

    def reject(function):
        nonlocal rejected
        try:
            function()
        except (ValueError, RuntimeError, TypeError):
            rejected += 1
        else:
            raise ValueError('Altered lookup evidence was accepted')

    original_kinds = ['complete', 'cleanup', 'model', 'artifact', 'source', 'reference',
        'input', 'scope', 'count', 'order', 'constructor', 'core', 'options', 'selection',
        'converted', 'rows', 'sql', 'trace', 'trace_chain']
    native_kinds = ['input', 'scope', 'count', 'order', 'constructor', 'manual', 'lookup', 'after',
        'manual_state', 'lookup_state', 'after_state', 'core', 'options', 'selection', 'converted',
        'rows', 'loaded_type', 'json', 'scalar_type', 'sql', 'params', 'operation', 'comment',
        'purpose', 'audit_reason', 'debug_sql', 'pretty_sql', 'context', 'trace', 'trace_chain',
        'result_count', 'result_type', 'affected_rows', 'summary']
    refusal_kinds = ['complete', 'outcome', 'cleanup', 'publication', 'model', 'references',
        'sources', 'compiler_exit', 'error_count', 'error_code', 'error_message', 'cpp', 'probe']
    for module in [gate, imported]:
        before, refusal_before = module.canonical(original), module.canonical(refusal)
        module.observations(original, original, source)
        values = module.cpp_observations(original, original, source)
        module.compare(copy.deepcopy(values), values)
        module.inherited_refusal(refusal)
        module.inputs()
        positives += 5
        for kind in original_kinds:
            bad = copy.deepcopy(original)
            result = bad['maintainer_probe']['observation']
            first = result['cases'][0]['value']
            logged = next(row['value'] for row in result['cases'] if row['value'].get('logs'))
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'cleanup': bad['owned_directory_removed'] = False
            elif kind == 'model': bad['model_sha256'] = '0' * 64
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'reference': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'input': result['input'] += '\n'
            elif kind == 'scope': result['scope'] = 'inherited'
            elif kind == 'count': result['cases'].pop()
            elif kind == 'order': result['cases'].reverse()
            elif kind == 'constructor':
                next(row['value'] for row in result['cases'] if set(row['value']) == {'error'})['error'] += '!'
            elif kind in ['core', 'options', 'selection', 'converted']:
                first['after_state'][kind] += '!'
            elif kind == 'rows': logged['rows'] = []
            elif kind == 'sql': logged['logs'][0]['sql'] += '!'
            elif kind == 'trace': logged['logs'][0]['trace'].pop()
            elif kind == 'trace_chain': logged['logs'][0]['trace_chain'].pop()
            job.require(module.canonical(bad) != before, 'An original corruption must change data')
            reject(lambda: module.observations(bad, bad, source))
        for kind in native_kinds:
            bad = copy.deepcopy(values)
            first = bad['cases'][0]['value']
            logged = next(row['value'] for row in bad['cases'] if row['value'].get('logs'))
            entity = next(row['value']['rows'][0] for row in bad['cases']
                if row['value'].get('rows') and 'loaded' in row['value']['rows'][0])
            if kind == 'input': bad['input'] += '\n'
            elif kind == 'scope': bad['scope'] = 'inherited'
            elif kind == 'count': bad['cases'].pop()
            elif kind == 'order': bad['cases'].reverse()
            elif kind == 'constructor':
                next(row['value'] for row in bad['cases'] if set(row['value']) == {'error'})['error'] += '!'
            elif kind in ['manual', 'lookup', 'after']: first[kind] += '!'
            elif kind in ['manual_state', 'lookup_state', 'after_state']: first[kind] = {}
            elif kind in ['core', 'options', 'selection', 'converted']: first['lookup_state'][kind] += '!'
            elif kind == 'rows': logged['rows'] = []
            elif kind == 'loaded_type': entity['loaded']['id'] = int(entity['loaded']['id'])
            elif kind == 'json': entity['json']['name'] += '!'
            elif kind == 'scalar_type':
                next(row['value'] for row in bad['cases'] if row['value'].get('scalar') is not None)['scalar'] = False
            elif kind in module.LOG_FIELDS:
                current = logged['logs'][0][kind]
                logged['logs'][0][kind] = current + ['changed'] if isinstance(current, list) else 'changed'
            job.require(module.canonical(bad) != module.canonical(values), 'A native corruption must change data')
            reject(lambda: module.compare(bad, values))
        for kind in refusal_kinds:
            bad = copy.deepcopy(refusal)
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'outcome': bad['outcome'] = 'resolved'
            elif kind == 'cleanup': bad['owned_directory_removed'] = False
            elif kind == 'publication': bad['publication_directory_removed'] = False
            elif kind == 'model': bad['model_sha256'] = '0' * 64
            elif kind == 'references': bad['references_after'] = {}
            elif kind == 'sources': bad['original_sources_after'] = {}
            elif kind == 'compiler_exit':
                next(step for step in bad['steps'] if step['label'] == 'original_compile')['exit_code'] = 0
            elif kind == 'error_count': bad['compiler_errors'].pop()
            elif kind == 'error_code': bad['compiler_errors'][0]['code'] = 'E0000'
            elif kind == 'error_message': bad['compiler_errors'][0]['message'] += '!'
            elif kind == 'cpp': bad['cpp_sources'] = {}
            elif kind == 'probe': bad['maintainer_probe'] = {}
            job.require(module.canonical(bad) != refusal_before, 'A refusal corruption must change data')
            reject(lambda: module.inherited_refusal(bad))
        reject(lambda: module.observations(original, original, source + b'\n'))
        reject(lambda: module.observations(original, original, bytearray(source)))
        mixed = copy.deepcopy(original)
        mixed['configuration'] = {}
        reject(lambda: module.observations(original, mixed, source))
        for name, function in [('CORPUS', module.inputs), ('SQL', module.inputs),
                                ('INHERITED_MODEL', lambda: module.inherited_refusal(refusal))]:
            with tempfile.TemporaryDirectory(prefix='teaql_lookup_controls_') as directory:
                previous = getattr(module, name)
                path = Path(directory) / 'changed_input'
                path.write_bytes(previous.read_bytes() + b'\n')
                try:
                    setattr(module, name, path)
                    reject(function)
                finally:
                    setattr(module, name, previous)
            job.require(not Path(directory).exists(), 'Remove owned control inputs')
        job.require(module.canonical(original) == before
            and module.canonical(refusal) == refusal_before, 'Never mutate measured original evidence')
    expected = 2 * (len(original_kinds) + len(native_kinds) + len(refusal_kinds) + 6)
    job.require(positives == 10 and rejected == expected, 'Complete every direct/imported lookup control')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        positives=positives, corruptions_rejected=rejected, ordinary_cases=480,
        inherited_unavailable_inputs=48, actual_inherited_compiler_errors=20, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
