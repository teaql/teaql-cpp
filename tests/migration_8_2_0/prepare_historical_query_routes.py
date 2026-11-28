"""Freeze explicit original observer roles and protect shared current consumers."""
import argparse
import gzip
import json
from pathlib import Path

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_query_complete_routing_preparation import family, analyze, inventory
from historical_query_shared_current_consumers import classify


def prepare(profile, document):
    build = ROOT / ('build_native_current' if profile == 'native' else 'build_modules_native')
    current = classify(document, profile, build)
    rows = inventory(document)
    specification = next(p for p in family()['profiles'] if p['preset'] == profile)
    analysis = analyze(document, profile)
    # Python-driven current consumers reference their candidate after --cpp,
    # rather than in argv[0]. Preserve every exact target-valued argument.
    outside = {}
    for name, row in rows.items():
        if name in specification['tests']:
            continue
        for argument in row.get('command', []):
            candidate = argument.partition('=')[2] if argument.startswith('--') and '=' in argument else argument
            target = Path(candidate).name
            if target in specification['targets']:
                outside.setdefault(target, set()).add(name)
    require(set(current['current_targets']) <= set(outside), 'Keep every direct current Context target')
    current['current_targets'] = sorted(outside)
    current['current_checks'] = sorted(set().union(*outside.values()))
    exclusive, shared = {}, {}
    for entry in analysis['source_fixtures']:
        if entry['existing_historical_fixture']:
            continue
        destination = shared if entry['outside_consumers'] else exclusive
        for name in entry['owners']:
            require(name not in analysis['requested_original_checks'], 'A source owner cannot also be a comparison')
            destination[name] = entry
    prefix = 'teaql_' + ('module_' if profile == 'modules_native' else '')
    preceding_targets = {prefix + stem for stem in ['inmemory_source_probe', 'mutation_debug_probe',
                                                     'mutation_model_api_probe']}
    require(preceding_targets <= set(specification['targets']), 'Preserve every preceding historical target')
    pure = set(specification['targets']) - preceding_targets - set(current['current_targets'])
    return {'comparison_tests': analysis['new_route_candidates'],
        'historical_source_owners': exclusive, 'current_shared_source_owners': shared,
        'historical_only_targets': sorted(pure), 'preceding_historical_targets': sorted(preceding_targets),
        'shared_current_targets': current['current_targets'],
        'shared_current_checks': current['current_checks'],
        'preceding_historical_checks': analysis['already_historical_checks'],
        'original_checks': specification['tests'], 'original_fixture_closure': specification['fixture_closure'],
        'current_query_units': analysis['current_unit_checks'],
        'protected_migration_checks': analysis['protected_migration_checks'],
        'scope': 'Only explicit old comparisons/exclusive source owners delegate; shared Context binaries remain current'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    require(not args.output.exists(), 'Preserve an existing qualified role manifest')
    profiles = {}
    for profile in ['native', 'modules_native']:
        raw = BASE / ('historical_query_active_' + profile + '_before.json')
        document = strict_json(raw.read_text())
        value = prepare(profile, document)
        compressed = raw.with_suffix('.json.gz')
        require(not compressed.exists(), 'Preserve the preceding full registry archive')
        compressed.write_bytes(gzip.compress(raw.read_bytes(), mtime=0))
        value.update(before_inventory=str(compressed.relative_to(ROOT)),
                     before_inventory_sha256=digest(compressed))
        profiles[profile] = value
    result = {'schema': 'teaql.cpp.historical_query_active_roles.v1',
        'cpp_original_commit': '77652acb641c07a42546b4d90240b38bafd92e61',
        'rust_original_commit': 'fe82a18982415f1746df9a2cf7c42f5e9abdc6d3',
        'active_runtime_commit': 'ebbc6c3ef3f241e4f35f4db997944fe31853cc51',
        'complete_original_family_sha256': digest(BASE / 'historical_query_complete_family_manifest.json'),
        'profiles': profiles, 'active_routing_qualified': False, 'whole_goal_complete': False}
    args.output.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({profile: {key: len(value[key]) for key in ['comparison_tests',
        'historical_source_owners', 'current_shared_source_owners', 'historical_only_targets',
        'shared_current_targets', 'shared_current_checks']} for profile, value in profiles.items()}))


if __name__ == '__main__':
    main()
