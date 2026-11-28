"""Admit the exact unchanged-body location move from Runtime to Core."""
import json
from pathlib import Path

import location_move_recipe as recipe
import m6_generated_views_sources as parent
from m6_generated_views_sources import (predecessor_sources, validate_package_cmake,
    validate_publication_cmake, require, digest, ROOT, BASE, CMAKE_PREDECESSOR_SHA256)

PREDECESSOR = BASE / 'm6_location_move_predecessor.json'
PREDECESSOR_SHA256 = '722e0b8a0c22954dc3a98ee29968272fd6c02c07214615b3d408177371b182d7'
RECIPE_SHA256 = '96098aa898822e4d84096e85697038413cfdd4727138b45125bf9654b9f27139'
MOVED = recipe.PATHS[:4]
ADDED = [recipe.CORE_HEADER, recipe.CORE_SOURCE]
ACCEPTANCE = recipe.PATHS[5:]


def transition():
    data = PREDECESSOR.read_bytes()
    require(digest(data) == PREDECESSOR_SHA256,
            'Preserve the measured location-move predecessor')
    require(digest(Path(recipe.__file__).read_bytes()) == RECIPE_SHA256,
            'Preserve the exact unchanged-body extraction recipe')
    value = json.loads(data)
    expected = parent.predecessor()['production_sha256'].copy()
    expected.update(parent.CHANGED)
    expected.update(parent.OWNERS)
    checkpoint = BASE / 'm6_generated_views_checkpoint.json'
    require(digest(Path(parent.__file__).read_bytes()) == value['prior_guard_sha256']
        and digest(checkpoint.read_bytes()) == value['prior_checkpoint_sha256']
        and json.loads(checkpoint.read_bytes())['production_sha256'] == expected
        and value['production_sha256'] == expected
        and value['semantic_acceptance_of_future_changes'] is False,
        'Keep the preceding generated-view qualification separate from this move')
    outputs = recipe.expected_sources(value['preimages'])
    for name in MOVED:
        require(value['preimages'][name]['sha256'] == expected[name],
                'Bind moved declarations and bodies to their qualified predecessor')
    require(not set(ADDED).intersection(expected), 'The new Core owners must be additions')
    return value, outputs


def validate_move_acceptance(name, data, old_checksum):
    value, outputs = transition()
    require(name in ACCEPTANCE and type(data) is bytes
        and old_checksum == value['preimages'][name]['sha256']
        and data == outputs[name],
        'Only the exact Core module export and lookup additions are admitted: ' + name)


def current_sources():
    value, outputs = transition()
    sources = value['production_sha256'].copy()
    sources.update({name: digest(outputs[name]) for name in MOVED + ADDED})
    predecessor_sources()
    actual = set()
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    require(not path.is_symlink(), 'A production owner cannot be a symbolic alias')
                    actual.add(str(path.relative_to(ROOT)))
    require(actual == set(sources), 'Every production owner requires exact source admission')
    for name, checksum in sources.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path.read_bytes()) == checksum,
                'An unqualified location-move production source changed: ' + name)
    for name in [recipe.PATHS[4], *ACCEPTANCE]:
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and path.read_bytes() == outputs[name],
                'Preserve the exact Core build and module registration: ' + name)
    validate_publication_cmake((ROOT / 'teaql_runtime/CMakeLists.txt').read_bytes(),
                               CMAKE_PREDECESSOR_SHA256)
    return sources
