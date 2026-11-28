"""Reject altered graph evidence through direct/imported Python validators."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_graph_save_oracle as oracle
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every generated graph evidence check')
    spec = importlib.util.spec_from_file_location('imported_graph_save_oracle', Path(oracle.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(oracle.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/generated_graph_save_8_2_0_original.rs').read_bytes()
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, RuntimeError, TypeError):
            rejected += 1
        else:
            raise ValueError('An altered graph operation was accepted')

    kinds = ['complete', 'artifact', 'source', 'reference', 'model', 'input', 'case', 'order',
             'check', 'resolution', 'plan_value', 'plan_order', 'original_version', 'audit',
             'audit_trace', 'governance', 'fix_evidence', 'stored', 'outcome_type', 'error_cause']
    for module in [oracle, imported]:
        before = copy.deepcopy(original)
        module.observations(original, original, source)
        job.require(module.canonical(before) == module.canonical(original), 'Do not mutate original evidence')
        for kind in kinds:
            bad = copy.deepcopy(original)
            values = bad['maintainer_probe']['observation']
            row = values['cases'][0]
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'reference': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'model': bad['model_sha256'] = '0' * 64
            elif kind == 'input': values['input'] += '\n'
            elif kind == 'case': values['cases'].pop()
            elif kind == 'order': values['cases'].reverse()
            elif kind == 'check': row['checks'] = []
            elif kind == 'resolution': row['resolutions'] = []
            elif kind == 'plan_value': row['plans'][0]['operations'][0]['values']['name'] = 'tampered'
            elif kind == 'plan_order': row['plans'][0]['operations'].reverse()
            elif kind == 'original_version': row['plans'][0]['operations'][0]['version'] = 42
            elif kind == 'audit': row['audits'].pop()
            elif kind == 'audit_trace': row['audits'][0]['trace'] = []
            elif kind == 'governance': row['audits'][0]['governance']['executionMatchesPolicy'] = False
            elif kind == 'fix_evidence': row['fixEvidence'] = []
            elif kind == 'stored': row['stored']['entries'][0][3] = 99
            elif kind == 'outcome_type': row['outcome']['ok'] = 1
            elif kind == 'error_cause':
                next(item for item in values['cases'] if item['id'] == 'committed/audit_delivery_failure')['outcome']['error']['cause'] = None
            reject(lambda: module.observations(bad, bad, source))
        reject(lambda: module.observations(original, original, bytearray(source)))
        previous = module.CORPUS
        with tempfile.TemporaryDirectory(prefix='teaql_graph_save_input_') as directory:
            path = Path(directory) / 'cases.json'
            path.write_bytes(previous.read_bytes() + b'\n')
            try:
                module.CORPUS = path
                reject(lambda: module.observations(original, original, source))
            finally:
                module.CORPUS = previous
        job.require(not Path(directory).exists(), 'Remove owned graph input copies')
        module.observations(original, original, source)
    job.require(rejected == 44, 'Complete every direct/imported graph validation check')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_records=12, corruptions_rejected=rejected, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
