#!/usr/bin/env python3
"""Exercise source-bound symbol admission, exact comparison and imported guards."""
import argparse
import copy
import gzip
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import indexed_symbols_contract as c


def rejects(callback):
    try:
        callback()
    except (c.ContractError, OSError, TypeError, ValueError, KeyError):
        return
    raise c.ContractError("Corrupt dictionary evidence was admitted")


def changed(value, callback):
    result = copy.deepcopy(value)
    callback(result)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    corpus = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    good = c.load_original(args.expected, corpus)
    directory = args.expected.parent.resolve()
    receipt = c.strict_json((directory / "report.json").read_text())
    bad_corpora = [None, [], {}, True]
    for mutation in [lambda x: x.update(runtime_commit="0" * 40), lambda x: x.update(schema="unknown"),
                     lambda x: x["cases"].pop(), lambda x: x["cases"].reverse(),
                     lambda x: x["slots"].__setitem__(0, False), lambda x: x["integers"].pop(),
                     lambda x: x["cases"][0].update(entity=False), lambda x: x["cases"][1]["fields"].append("other"),
                     lambda x: x["source_sha256"].update({c.SOURCES[0]: "0" * 64})]:
        bad_corpora.append(changed(corpus, mutation))
    bad_records = [None, [], {}, True]
    for mutation in [lambda x: x.pop(), lambda x: x.reverse(), lambda x: x.__setitem__(1, copy.deepcopy(x[0])),
                     lambda x: x[0].update(unknown=True), lambda x: x[0]["input"].update(entity=False),
                     lambda x: x[0].update(name=False), lambda x: x[0].update(validation=False),
                     lambda x: x[0]["field_access"].pop(), lambda x: x[0]["relation_access"].__setitem__(0, 7),
                     lambda x: x[0]["field_lookup"].__setitem__(0, False),
                     lambda x: x[0]["relation_lookup"].__setitem__(0, 4294967296),
                     lambda x: x[0].update(same_layout_self=1), lambda x: x[0].update(same_layout_duplicate=True),
                     lambda x: x[0]["model_debug"].__setitem__(0, "different"),
                     lambda x: x[0]["entity_debug"].pop(), lambda x: x[0]["integer_debug"][0][0].pop(),
                     lambda x: x[0]["integer_debug"][0][0].__setitem__(0, "wrong"),
                     lambda x: x[0]["id_properties"][0].__setitem__(0, False),
                     lambda x: x[0]["id_properties"][0].__setitem__(3, True)]:
        bad_records.append(changed(good, mutation))
    bad_receipts = [None, [], {}, True]
    for key in list(receipt):
        value = copy.deepcopy(receipt)
        del value[key]
        bad_receipts.append(value)
    for mutation in [lambda x: x.update(exit_code=False), lambda x: x.update(build_exit_code=1),
                     lambda x: x.update(run_exit_code=1), lambda x: x.update(sources_unchanged=False),
                     lambda x: x.update(owned_directory_removed=False), lambda x: x.update(binary_sha256="0" * 64),
                     lambda x: x.update(rustc_sha256="0" * 64), lambda x: x["build_command"].pop()]:
        bad_receipts.append(changed(receipt, mutation))
    spec = importlib.util.spec_from_file_location("indexed_symbols_contract_imported", Path(c.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    for module in [c, imported]:
        module.validate_corpus(corpus)
        module.compare_observations(good, good, corpus)
        module.validate_original(receipt, directory, corpus)
        for value in bad_corpora:
            rejects(lambda: module.validate_corpus(value))
        for value in bad_records:
            rejects(lambda: module.compare_observations(good, value, corpus))
        for value in bad_receipts:
            rejects(lambda: module.validate_original(value, directory, corpus))
    with tempfile.TemporaryDirectory(prefix="teaql_indexed_symbols_controls_") as temporary:
        owned = Path(temporary)
        copied = owned / "original"
        shutil.copytree(directory, copied)
        c.load_original(copied / "observations.json.gz", corpus)
        for name in receipt["artifacts"]:
            original = (copied / name).read_bytes()
            (copied / name).write_bytes(b"corrupted")
            rejects(lambda: c.load_original(copied / "observations.json.gz", corpus))
            (copied / name).write_bytes(original)
        marker = owned / "candidate_executed"
        fake = owned / "candidate"
        fake.write_text("#!/usr/bin/env python3\nfrom pathlib import Path\nPath(" + repr(str(marker)) + ").write_text('executed')\n")
        fake.chmod(0o700)
        malformed = owned / "malformed"
        malformed.mkdir()
        (malformed / "report.json").write_text("{}")
        (malformed / "observations.json.gz").write_bytes(gzip.compress(b"[]"))
        flags = ["-O"] if sys.flags.optimize else []
        command = [sys.executable, *flags, str(Path(c.__file__)), "--mode", "compare", "--cpp", str(fake)]
        for path in [owned / "missing", malformed / "observations.json.gz", directory / "report.json"]:
            step = subprocess.run([*command, "--expected", str(path)], capture_output=True, text=True)
            c.require(step.returncode != 0 and not marker.exists(), "Invalid reference evidence executed a candidate")
    c.require(not owned.exists(), "Owned admission controls remain")
    print(json.dumps({"optimized": bool(sys.flags.optimize), "invalid_corpora": len(bad_corpora),
        "invalid_observation_sets": len(bad_records), "invalid_receipts": len(bad_receipts),
        "corrupted_artifacts": len(receipt["artifacts"]), "invalid_cli_before_candidate": 3,
        "direct_and_imported_helpers": True, "owned_controls_removed": True}))


if __name__ == "__main__":
    main()
