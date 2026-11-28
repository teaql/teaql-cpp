"""Materialize maintained topology probe variants without editing generated SDKs."""
import argparse
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TEMPLATE = ROOT/'tests/support/constant_topology_original.rs.in'


def variants():
    source = TEMPLATE.read_text()
    marker = '__TOPOLOGY_HELPERS__'
    if source.count(marker) != 1:
        raise RuntimeError('Require one declared topology helper slot')
    regular = '''fn category_request() -> domain::CategoryRequest {
    domain::Q::categories().select_self_fields()
}
fn parent_read(_: &domain::Status) -> Json {
    json!({"value":null,"state":"NotApplicable","wire":null})
}
fn extra_sql() -> &'static str {
    "INSERT INTO category_data(id,platform,code,version) VALUES(999,1,'EXTRA_CATEGORY',4); INSERT INTO status_data(id,platform,category,code,version) VALUES(777,1,999,'EXTRA',4)"
}
'''
    parent = '''fn category_request() -> domain::CategoryRequest {
    domain::Q::categories().select_self_fields().select_parent()
}
fn parent_read(entity: &domain::Status) -> Json {
    expression_read(domain::E::status(entity).get_category().get_parent().get_code().try_eval())
}
fn extra_sql() -> &'static str {
    "INSERT INTO category_data(id,platform,parent,code,version) VALUES(999,1,1,'EXTRA_CATEGORY',4); INSERT INTO status_data(id,platform,category,code,version) VALUES(777,1,999,'EXTRA',4)"
}
'''
    return {ROOT/'tests/parity/constant_topology_8_2_0_original.rs':source.replace(marker,regular),
        ROOT/'tests/parity/constant_topology_self_8_2_0_original.rs':source.replace(marker,parent)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true')
    args = parser.parse_args()
    for path,source in variants().items():
        if args.check:
            if not path.is_file() or path.read_text() != source:
                raise RuntimeError('Materialized topology observation source differs: '+str(path))
        else:
            if path.exists():
                raise RuntimeError('Preserve the existing materialized topology observer')
            path.write_text(source)


if __name__ == '__main__':
    main()
