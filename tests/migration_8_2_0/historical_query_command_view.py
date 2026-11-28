"""Validate an exact path-only view of the retained original native command registry."""
import copy
import os
from pathlib import Path

from historical_query_inputs import ROOT, require
from historical_query_routing_preparation import inventory
from stream_capture_decision_contract import same


def canonical(document, checkout, build):
    inventory(document)
    checkout, build = Path(checkout), Path(build)
    require(checkout.is_absolute() and build.is_absolute() and checkout != ROOT
            and '..' not in checkout.parts and '..' not in build.parts,
            'The original checkout and separate observer directory must be explicit absolute paths')
    old_build = checkout / 'build_native_current'
    result = copy.deepcopy(document)
    for row in result['tests']:
        if 'command' not in row:
            continue
        command = []
        for argument in row['command']:
            if argument == str(old_build) or argument.startswith(str(old_build) + os.sep):
                argument = str(build) + argument[len(str(old_build)):]
            elif argument.startswith(str(checkout) + os.sep):
                argument = str(ROOT) + argument[len(str(checkout)):]
            command.append(argument)
        row['command'] = command
    return result


def validate(document, view, checkout, build):
    require(same(view, canonical(document, checkout, build)),
            'The complete original command registry differs beyond its declared path locations')
    return view
