#!/usr/bin/env python3
"""Additional logger destinations must contain their lock sibling in the owned tree."""
import posixpath
from urllib.parse import unquote

from runtime_logging_contract import COMMIT, HERE, ROOT, SCHEMA, ContractError, checked_json, digest, equivalent, observe as base_observe, validate_expected, validate_original_test_log
from runtime_logging_contract import corpus_inputs as base_corpus_inputs


def validate_destination(case):
    data = case["input"]
    if data.get("mode") == "size":
        return
    environment = data.get("environment")
    if environment is None:
        environment = case["process_environment"]
    endpoint = environment.get("TEAQL_LOG_ENDPOINT")
    if not endpoint or endpoint in {"stdout", "stderr", "-"}:
        return  # The base corpus admission already checks default destinations.
    path = endpoint.replace("$ROOT", "/teaql-owned-root")
    if path.startswith("file:"):
        path = "".join(c for c in path[5:] if c not in "\t\r\n").replace("\\", "/").rstrip("".join(chr(i) for i in range(33)))
        if path.startswith("//"):
            _, separator, path = path[2:].partition("/")
            path = "/" + path if separator else "/"
        elif not path.startswith("/"):
            path = "/" + path
        path = unquote(path.split("?", 1)[0].split("#", 1)[0])
    elif "://" in path:
        return
    elif not path.startswith("/"):
        path = "/teaql-owned-root/" + path
    if not posixpath.normpath(path).startswith("/teaql-owned-root/"):
        raise ContractError("A destination and its sibling lock must remain inside the owned directory")


def corpus_inputs(path):
    corpus = base_corpus_inputs(path)
    for case in corpus["cases"]:
        validate_destination(case)
    return corpus


def observe(executable, case, base_environment=None):
    validate_destination(case)
    return base_observe(executable, case, base_environment)
