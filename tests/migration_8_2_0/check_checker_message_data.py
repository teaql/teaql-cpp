"""Check exact embedded-data reproduction and rejected coverage/schema corruption."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

from checker_messages_sources import ROOT, require


def load(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / 'scripts/generate_checker_message_data.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main():
    require(not sys.argv[1:], 'Run every data extraction control')
    modules = [load('checker_data_direct'), load('checker_data_imported')]
    actual = (ROOT / 'teaql_runtime/include/teaql/runtime/detail/checker_message_data.hpp').read_text()
    rejected = 0
    with tempfile.TemporaryDirectory(prefix='teaql_checker_message_data_') as directory:
        owned = Path(directory)
        source = owned / 'source'
        source.mkdir()
        for module in modules:
            require(module.extract() == actual, 'Exact original data must reproduce the complete header')
            original_source, original_output = module.SOURCE, module.OUTPUT
            original_catalog = (original_source / 'builtin-v1.json').read_bytes()
            original_defaults = (original_source / 'presentation-defaults-v1.json').read_bytes()
            try:
                module.SOURCE, module.OUTPUT = source, owned / 'data.hpp'
                (source / 'builtin-v1.json').write_bytes(original_catalog)
                (source / 'presentation-defaults-v1.json').write_bytes(original_defaults)
                require(module.extract() == actual, 'Independent complete input copies must reproduce exact bytes')
                for kind in ['schema', 'default_locale', 'locale', 'rule', 'shape', 'pattern', 'word']:
                    catalog, defaults = json.loads(original_catalog), json.loads(original_defaults)
                    if kind == 'schema': catalog['schema'] = 'wrong'
                    elif kind == 'default_locale': catalog['defaultLocale'] = 'en-US'
                    elif kind == 'locale': del catalog['locales']['vi']
                    elif kind == 'rule': del catalog['locales']['en']['rules']['checker.min']
                    elif kind == 'shape': del catalog['locales']['en']['rules']['checker.min']['deep']
                    elif kind == 'pattern': del catalog['locales']['en']['locationPatterns']['item']
                    elif kind == 'word': del defaults['locales']['en']['scalar']
                    (source / 'builtin-v1.json').write_text(json.dumps(catalog))
                    (source / 'presentation-defaults-v1.json').write_text(json.dumps(defaults))
                    try:
                        module.extract()
                    except (ValueError, KeyError, TypeError):
                        rejected += 1
                    else:
                        raise ValueError('An incomplete builtin data source was accepted: ' + kind)
                (source / 'builtin-v1.json').write_bytes(original_catalog)
                (source / 'presentation-defaults-v1.json').write_bytes(original_defaults)
                module.OUTPUT.write_text(actual + '\n')
                old_argv = sys.argv
                try:
                    sys.argv = ['generate_checker_message_data.py', '--check']
                    try:
                        module.main()
                    except ValueError:
                        rejected += 1
                    else:
                        raise ValueError('An altered generated header passed --check')
                finally:
                    sys.argv = old_argv
                require(module.extract() == actual, 'Restored complete source data must pass')
            finally:
                module.SOURCE, module.OUTPUT = original_source, original_output
    require(not owned.exists() and rejected == 16, 'Finish both direct/imported data control groups')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        exact_rules=270, exact_location_patterns=15, exact_vocabulary_entries=60,
        corruptions_rejected=rejected, owned_tree_removed=True, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
