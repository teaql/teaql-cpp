//! Additional assertions against the unmodified, exact Rust 8.2.0 crates.
//! These qualify Binary only, not the entire provider or JSON graph contract.
use std::sync::{Arc, Mutex};
use teaql_core::Value;
use teaql_provider_sqlite::SqliteMutationExecutor;
use teaql_sql::{CompiledQuery, DatabaseKind, render_sql_value};

fn query(sql: &str, params: Vec<Value>) -> CompiledQuery {
    CompiledQuery {
        log_context: Default::default(),
        sql: sql.into(),
        params,
        comment: None,
    }
}

#[test]
fn binary_carrier_json_and_debug() {
    let value = Value::Binary(vec![0, 0xff, 0x27]);
    assert_eq!(value.try_binary(), Some(&[0, 255, 39][..]));
    assert_eq!(value.to_json_value().as_str(), Some("AP8n"));
    assert_eq!(format!("{value:?}"), "Binary([0, 255, 39])");
    assert_eq!(Value::Text("AP8n".into()).try_binary(), None);
    assert_eq!(Value::Binary(vec![]).to_json_value().as_str(), Some(""));
}

#[test]
fn canonical_standard_base64() {
    for (encoded, bytes) in [
        ("", &b""[..]),
        ("Zg==", &b"f"[..]),
        ("Zm8=", &b"fo"[..]),
        ("Zm9v", &b"foo"[..]),
        ("Zm9vYg==", &b"foob"[..]),
        ("Zm9vYmE=", &b"fooba"[..]),
        ("Zm9vYmFy", &b"foobar"[..]),
        ("AP8n", &[0, 255, 39][..]),
    ] {
        let value = Value::binary_from_base64(encoded).expect("canonical fixture");
        assert_eq!(value.try_binary(), Some(bytes));
        assert_eq!(value.to_json_value().as_str(), Some(encoded));
    }
    for invalid in [
        "Z", "Zg", "Zg=", "Zh==", "Zm9=", "Zm=v", "=m9v", "Zg===",
        "Zg==AAAA", "Zg==\n", " Zg==", "Zg== ", "____", "----", "====",
    ] {
        assert!(Value::binary_from_base64(invalid).is_none(), "{invalid:?}");
    }
}

#[test]
fn sqlite_blob_empty_and_null_remain_distinct() {
    let connection = rusqlite::Connection::open_in_memory().unwrap();
    let executor = SqliteMutationExecutor::new(Arc::new(Mutex::new(connection)));
    let rows = executor.fetch_all_compact(&query(
        "SELECT ? AS payload, ? AS empty_payload, ? AS missing_payload, ? AS label",
        vec![Value::Binary(vec![0, 255, 39]), Value::Binary(vec![]),
             Value::TypedNull(teaql_core::DataType::Binary), Value::Text("AP8n".into())],
    )).unwrap();
    assert_eq!(rows[0].get("payload").unwrap().try_binary(), Some(&[0, 255, 39][..]));
    assert_eq!(rows[0].get("empty_payload").unwrap().try_binary(), Some(&[][..]));
    assert_eq!(rows[0].get("missing_payload"), Some(&Value::Null));
    assert_eq!(rows[0].get("label"), Some(&Value::Text("AP8n".into())));
}

#[test]
fn sqlite_diagnostic_bytes_are_exact() {
    assert_eq!(render_sql_value(&Value::Binary(vec![0, 255, 39]), DatabaseKind::Sqlite).unwrap(), "X'00ff27'");
    assert_eq!(render_sql_value(&Value::Binary(vec![]), DatabaseKind::Sqlite).unwrap(), "X''");
}
