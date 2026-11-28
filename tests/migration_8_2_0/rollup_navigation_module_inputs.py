"""Source ownership helpers for unchanged-function roll-up navigation module exports."""
import base64
import gzip
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BASE = ROOT / 'measurements/migration/2026_11_23_rust_8_2_0'
PARENT = BASE / 'rollup_navigation_source_freeze.json'
PREIMAGES = BASE / 'rollup_navigation_module_parent_inputs.json'


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def strict_json(text):
    def pairs(entries):
        value = {}
        for key, item in entries:
            require(key not in value, 'Duplicate JSON key: ' + key)
            value[key] = item
        return value

    def invalid(value):
        raise ValueError('Non-finite JSON: ' + value)

    return json.loads(text, object_pairs_hook=pairs, parse_constant=invalid)


def capture(paths):
    """Capture each frozen parent input before its first navigation module export edit."""
    parent = strict_json(PARENT.read_text())
    original = parent['production_sha256'] | parent['acceptance_sha256']
    saved = strict_json(PREIMAGES.read_text())
    require(saved['parent_sha256'] == digest(PARENT), 'Parent freeze changed')
    for name in paths:
        require(name in original, 'Not a frozen parent input: ' + name)
        if name in saved['inputs']:
            entry = saved['inputs'][name]
            before = gzip.decompress(base64.b64decode(entry['gzip_base64'], validate=True))
            require(hashlib.sha256(before).hexdigest() == original[name] == entry['sha256'],
                    'Invalid captured preimage: ' + name)
            continue
        path = ROOT / name
        require(digest(path) == original[name], 'Uncaptured source change: ' + name)
        saved['inputs'][name] = {
            'sha256': original[name],
            'gzip_base64': base64.b64encode(gzip.compress(path.read_bytes(), mtime=0)).decode(),
        }
    PREIMAGES.write_text(json.dumps(saved, indent=2) + '\n')


if __name__ == '__main__':
    import sys
    capture(sys.argv[1:])
