"""Reject corruption in archived current inventories without changing retained evidence."""
import copy
import gzip
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile
from unittest.mock import patch
import historical_query_routing_preparation as gate


def main():
    count = 0
    spec = importlib.util.spec_from_file_location('imported_saved_query_preparation', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    with tempfile.TemporaryDirectory(prefix='teaql_query_saved_preparation_controls_', dir=gate.ROOT) as temporary:
        owned = Path(temporary)
        source = owned / 'initial.py.gz'
        shutil.copyfile(gate.INITIAL_OBSERVER, source)
        for profile in gate.BUILD_NAMES:
            record, actual = gate.saved(profile)
            raw = (gate.ROOT / record['inventory_path']).read_bytes()
            stem = owned / ('historical_query_current_' + profile + '_before')
            record_path, archive = stem.with_suffix('.json'), stem.with_suffix('.json.gz')
            good = copy.deepcopy(record)
            good['inventory_path'] = str(archive.relative_to(gate.ROOT))

            def restore(value=good, data=raw):
                archive.write_bytes(data)
                record_path.write_text(json.dumps(value, indent=2) + '\n')

            for module in [gate, imported]:
                with patch.object(module, 'BASE', owned), patch.object(module, 'INITIAL_OBSERVER', source):
                    restore()
                    module.saved(profile)
                    for kind in ['archive_bytes', 'archive_hash', 'archive_path', 'observer', 'claimed_execution',
                                 'removed_protection', 'invented_shared_consumer', 'changed_registry']:
                        changed = copy.deepcopy(good)
                        data = raw
                        if kind == 'archive_bytes':
                            data = b'corrupted archive'
                        elif kind == 'archive_hash':
                            changed['inventory_sha256'] = 'wrong'
                        elif kind == 'archive_path':
                            changed['inventory_path'] = 'another_inventory.json.gz'
                        elif kind == 'observer':
                            changed['observer_sha256'] = 'unknown'
                        elif kind == 'claimed_execution':
                            changed['original_execution_qualified'] = True
                        elif kind == 'removed_protection':
                            changed['protected_migration_checks'] = []
                        elif kind == 'invented_shared_consumer':
                            changed['source_fixtures'][0]['outside_consumers'] = ['invented']
                        else:
                            corrupt = copy.deepcopy(actual)
                            corrupt['tests'] = [row for row in corrupt['tests'] if row['name'] != gate.CURRENT_UNITS[0]]
                            data = gzip.compress(json.dumps(corrupt).encode(), mtime=0)
                            changed['inventory_sha256'] = hashlib.sha256(data).hexdigest()
                        restore(changed, data)
                        try:
                            module.saved(profile)
                        except ValueError:
                            count += 1
                        else:
                            raise ValueError('Corrupt saved query preparation was admitted: ' + kind)
                    restore()
                    module.saved(profile)
    gate.require(not owned.exists(), 'Consumed saved-preparation controls survived')
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'valid_frontends': 2,
                      'imported_saved_corruptions_rejected': count, 'owned_outputs_removed': True}))


if __name__ == '__main__':
    main()
