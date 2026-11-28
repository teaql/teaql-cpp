"""Exercise imported original-test admission in ordinary and optimized Python."""
import json
from pathlib import Path
import re
import sys
import run_pending_dynamic_original_tests as gate

c = gate.c


def main():
    names = []
    for name in ['teaql-runtime/tests/dynamic_field_query.rs',
                 'teaql-provider-sqlite/tests/dynamic_field_storage.rs']:
        names += re.findall(r'#\[(?:tokio::)?test\]\s*(?:async\s+)?fn\s+(\w+)\s*\(',
                            (gate.REFERENCE / name).read_text())
    c.require(len(names) == len(set(names)) == 28, 'Original test inventory changed')
    log = (c.BASE / 'pending_dynamic_original_log_guard_discovery/unchanged_tests.log').read_text()
    c.require(gate.validate_test_log(log, names) == [23, 5] and
              log.count(gate.TELEMETRY_NOTICE) == 2, 'Valid complete original log rejected')
    synthetic = ('test first ... ' + gate.TELEMETRY_NOTICE + 'ok\n'
                 'test result: ok. 1 passed; 0 failed; 0 ignored;\n'
                 'test second ... ok\n'
                 'test result: ok. 1 passed; 0 failed; 0 ignored;\n')
    c.require(gate.validate_test_log(synthetic, ['first', 'second']) == [1, 1],
              'Valid isolated parser control rejected')
    invalid = [
        synthetic.replace('test first', 'test missing'),
        synthetic.replace('test second', 'test first'),
        synthetic.replace('test second ... ok\n', ''),
        synthetic.replace('1 passed', '2 passed', 1),
        synthetic.replace('0 ignored', '1 ignored', 1),
        synthetic.replace('0 failed', '1 failed', 1),
        synthetic.replace('test first ... ', 'test first ... ignored '),
        synthetic.replace('test second ... ok', 'test second ... FAILED'),
        synthetic.replace('test result: ok. 1 passed; 0 failed; 0 ignored;\n', '', 1),
        synthetic.replace(gate.TELEMETRY_NOTICE,
                          gate.TELEMETRY_NOTICE.rstrip() + ' changed\n'),
    ]
    for value in invalid:
        try:
            gate.validate_test_log(value, ['first', 'second'])
        except ValueError:
            continue
        raise ValueError('An altered original test log was accepted')
    print(json.dumps({'status': 'passed', 'optimized': bool(sys.flags.optimize),
                      'unchanged_original_tests': len(names), 'valid_logs': 2,
                      'imported_corruptions_rejected': len(invalid),
                      'runner_sha256': c.digest(Path(__file__))}))


if __name__ == '__main__':
    main()
