"""Admit the exact current inherited-graph diagnostic contract and its controls."""
from pathlib import Path

from historical_query_inputs import ROOT, BASE, require, strict_json, digest

PREDECESSOR = BASE / 'm7_post_build_fixture_predecessor.json'
PREDECESSOR_SHA256 = '02b44b9906ac108fb1733a64d43d25e8714b104b3ab0cfe9544fae2edba150da'
CASE_DIAGNOSTICS = BASE / 'm7_inherited_graph_case_diagnostics.json'
CASE_DIAGNOSTICS_SHA256 = '81dd6c8b356b4086f7d5560e98e558d12e88e57de4e0658136c870718b6ba588'
CONTRACT = 'tests/migration_8_2_0/inherited_graph_contract.py'
CONTROLS = 'tests/migration_8_2_0/inherited_graph_controls.py'
GUARD = 'tests/migration_8_2_0/historical_query_current_bindings.py'
OWNERS = {CONTRACT, CONTROLS}

DIAGNOSTIC_FUNCTION = '''def validate_candidate_stderr(value, cases):
    require(same(cases, canonical_cases()), "Complete canonical diagnostic case set required")
    expected = "".join("CHECKER_MESSAGE_LABEL_FALLBACK\\n" for case in cases
                       if case["input"]["scenario"] in {
                           "lifecycle", "governance", "partial_parent", "recovery_rejection"})
    require(type(value) is str and value == expected, "Candidate Checker diagnostic sequence differs")
    return {"checker_label_fallback_diagnostics": len(expected.splitlines())}


'''

DIAGNOSTIC_CONTROLS = '''    candidate_stderr = "".join("CHECKER_MESSAGE_LABEL_FALLBACK\\n" for case in cases
                               if case["input"]["scenario"] in {
                                   "lifecycle", "governance", "partial_parent", "recovery_rejection"})
    c.require(c.validate_candidate_stderr(candidate_stderr, cases)
              == {"checker_label_fallback_diagnostics": 12}, "Complete current Checker diagnostics")
    candidate_diagnostics = 0
    for bad in ["", candidate_stderr + "UNKNOWN\\n", candidate_stderr[:-1],
                candidate_stderr.replace("CHECKER_MESSAGE_LABEL_FALLBACK\\n", "", 1),
                candidate_stderr + "CHECKER_MESSAGE_LABEL_FALLBACK\\n",
                candidate_stderr.replace("LABEL_FALLBACK", "GENERIC_RULE"), None, 12]:
        rejected(lambda: c.validate_candidate_stderr(bad, cases), "current Checker diagnostics")
        candidate_diagnostics += 1
    rejected(lambda: c.validate_candidate_stderr(candidate_stderr, cases[:-1]),
             "incomplete current diagnostic case set")
    candidate_diagnostics += 1
'''


def predecessor():
    require(digest(PREDECESSOR) == PREDECESSOR_SHA256, 'Preserve all exact pre-correction gate sources')
    value = strict_json(PREDECESSOR.read_text())
    require(value['all_owned_compiler_and_test_processes_terminal'] is True,
            'The diagnostic correction follows a terminal integration run')
    return value


def replace(source, old, new):
    require(source.count(old) == 1, 'Keep the exact existing diagnostic/source guard boundary')
    return source.replace(old, new, 1)


def expected_source(name):
    source = predecessor()['files'][name]['source']
    if name == CONTRACT:
        source = replace(source, 'def candidate(binary, cases):\n',
                         DIAGNOSTIC_FUNCTION + 'def candidate(binary, cases):\n')
        return replace(source,
            '    require(result.returncode == 0 and not result.stderr, "Candidate graph process failed or wrote diagnostics")',
            '    require(result.returncode == 0, "Candidate graph process failed")\n'
            '    validate_candidate_stderr(result.stderr, cases)').encode()
    if name == CONTROLS:
        source = replace(source, '    for bad in [\'{"duplicate":1,"duplicate":2}\',',
                         DIAGNOSTIC_CONTROLS + '    for bad in [\'{"duplicate":1,"duplicate":2}\',')
        return replace(source,
            '                      "diagnostic_corruptions_rejected":diagnostics,',
            '                      "diagnostic_corruptions_rejected":diagnostics,\n'
            '                      "candidate_diagnostic_corruptions_rejected":candidate_diagnostics,').encode()
    require(name == GUARD, 'No unrelated acceptance owner may use this source transition')
    source = replace(source, 'import historical_query_active_routing as routing\n',
        'import historical_query_active_routing as routing\n'
        'from inherited_graph_diagnostic_sources import OWNERS as DIAGNOSTIC_OWNERS, validate_source as validate_diagnostic_source, validate_guard_source\n')
    source = replace(source, 'def pinned_inputs():\n',
        'def pinned_inputs():\n    validate_guard_source(Path(__file__).read_bytes())\n')
    return replace(source,
        '        else:\n            require(digest(path) == checksum,',
        '        elif name in DIAGNOSTIC_OWNERS:\n'
        '            validate_diagnostic_source(name, path.read_bytes(), checksum)\n'
        '            data["acceptance_sha256"][name] = digest(path)\n'
        '        else:\n            require(digest(path) == checksum,').encode()


def validate_source(name, body, previous_checksum):
    require(name in OWNERS and previous_checksum == predecessor()['files'][name]['sha256']
            and type(body) is bytes and body == expected_source(name),
            'Only the exact current diagnostic contract/control correction is qualified: ' + name)


def validate_guard_source(body):
    require(type(body) is bytes and body == expected_source(GUARD),
            'Keep all preceding current source identities and registration responsibilities')
    require(digest(CASE_DIAGNOSTICS) == CASE_DIAGNOSTICS_SHA256,
            'Keep the complete per-case current diagnostic evidence')
    rows = strict_json(CASE_DIAGNOSTICS.read_text())['cases']
    require(len(rows) == 24 and all(row['exit_code'] == 0 for row in rows),
            'Every declared diagnostic workflow must execute successfully')
    for row in rows:
        expected = 'CHECKER_MESSAGE_LABEL_FALLBACK\n' if row['case']['input']['scenario'] in {
            'lifecycle', 'governance', 'partial_parent', 'recovery_rejection'} else ''
        require(row['stderr'] == expected, 'Current diagnostic provenance differs')
