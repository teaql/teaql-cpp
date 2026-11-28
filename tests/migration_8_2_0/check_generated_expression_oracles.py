"""Validate whole generated profile and SQLite/E observations in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys

import generated_expression_profiles_oracle as profiles
import generated_expression_sqlite_oracle as sqlite
from m6_generated_expression_sources import require, BASE, ROOT


def imported(module, name):
    spec = importlib.util.spec_from_file_location(name, Path(module.__file__))
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


def controls(module, path, source, profile):
    original = json.loads(path.read_bytes())
    source = source.read_bytes()
    before = copy.deepcopy(original)
    module.observations(original, original, source)
    require(original == before, 'Native spelling adaptation must not change original evidence')
    rejected = 0
    kinds = ['complete', 'source', 'artifact', 'references', 'metadata', 'cleanup', 'source_type',
             'missing_case', 'reordered', 'duplicated', 'extra_field', 'coerced_ok', 'lost_value',
             'wrong_wire', 'wrong_human', 'lost_expression', 'double_broken', 'wrong_profile_or_sql',
             'changed_null', 'changed_guidance']
    for kind in kinds:
        invalid = copy.deepcopy(original)
        values = invalid['maintainer_probe']['observation']
        rows = values['cases'] if profile else values
        failure = rows[0] if profile else rows[0]['rank']
        if kind == 'complete': invalid['complete'] = 1
        elif kind == 'source': invalid['maintainer_probe']['source_sha256'] = '0' * 64
        elif kind == 'artifact': invalid['maintainer_probe']['artifacts'] = {}
        elif kind == 'references': invalid['references_after']['runtime_reference'] = '0' * 40
        elif kind == 'metadata': invalid['native_metadata'] = {}
        elif kind == 'cleanup': invalid['owned_directory_removed'] = False
        elif kind == 'missing_case': rows.pop()
        elif kind == 'reordered': rows.reverse()
        elif kind == 'duplicated': rows[1]['id'] = rows[0]['id']
        elif kind == 'extra_field': rows[0]['normalized'] = True
        elif kind == 'coerced_ok': failure['ok'] = 0
        elif kind == 'lost_value':
            if profile: rows[2]['value'] = None
            else: rows[1]['rank']['value'] = None
        elif kind == 'wrong_wire': failure['wire']['instancePath'] += '/changed'
        elif kind == 'wrong_human': failure['human'] += ' changed'
        elif kind == 'lost_expression': failure['wire']['originalExpression'] = None
        elif kind == 'double_broken': failure['wire']['expressionWithBrokenPoint'] += '<broken>'
        elif kind == 'wrong_profile_or_sql':
            if profile: values['profile'] = 'Unknown'
            else: rows[0]['sql'] = []
        elif kind == 'changed_null':
            if profile: rows[1]['value'] = 0
            else: rows[1]['advisor']['value'] = 0
        elif kind == 'changed_guidance': failure['wire']['suggestedFix']['action'] = 'guess'
        try:
            module.observations(invalid, invalid, bytearray(source) if kind == 'source_type' else source)
        except (ValueError, RuntimeError):
            rejected += 1
        else:
            raise ValueError('An altered generated E observation was admitted: ' + kind)
    require(rejected == len(kinds), 'Every oracle refusal must run')
    return rejected


def main():
    require(not sys.argv[1:], 'No filtering of generated E oracle controls is allowed')
    count = 0
    for module in [profiles, imported(profiles, 'imported_generated_expression_profiles')]:
        for filename, _ in module.REFERENCES.values():
            count += controls(module, BASE / filename,
                ROOT / 'tests/parity/generated_expression_profiles_8_2_0_original.rs', True)
    for module in [sqlite, imported(sqlite, 'imported_generated_expression_sqlite')]:
        count += controls(module, module.ORIGINAL,
            ROOT / 'tests/parity/generated_expression_sqlite_8_2_0_original.rs', False)
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        profiles=3, sqlite_cases=3, corruptions_rejected=count, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
