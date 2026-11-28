"""Pin the consumed original execution receipt before invoking the candidate."""
import argparse
import hashlib
import json
from pathlib import Path
import sys
import query_provenance_contract as c

REPORT_SHA256 = '13040ffdb2544bd3f0220cf5de68b6cdc1f4d217ff468c491fbdcd90a01ab84e'


def validate_report(value):
    body = (json.dumps(value, indent=2) + '\n').encode()
    c.require(hashlib.sha256(body).hexdigest() == REPORT_SHA256,
              'Original query execution receipt differs from the completed source-bound run')
    return value


def guard(path=c.ORIGINAL / 'report.json'):
    c.require(c.digest(path) == REPORT_SHA256, 'Original query receipt bytes changed')
    validate_report(c.strict_json(Path(path).read_text()))
    return c.expected()


def main():
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument('--reference-report', type=Path, default=c.ORIGINAL / 'report.json')
    args, remaining = parser.parse_known_args()
    guard(args.reference_report)
    sys.argv = [sys.argv[0], *remaining]
    c.main()


if __name__ == '__main__':
    main()
