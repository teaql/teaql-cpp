//! Observe unchanged exact Decimal kernels through the public provider.
use std::io::{self, BufRead};
use rusqlite::{Connection, Error, types::ValueRef};
use serde_json::{Value, json};
use teaql_provider_sqlite::SqliteMutationExecutor;

fn observe(connection: &Connection, input: &Value) -> Value {
    let result = (|| -> rusqlite::Result<Value> {
        for setup in input["setup"].as_array().unwrap() {
            connection.execute_batch(setup.as_str().unwrap())?;
        }
        let mut statement = connection.prepare(input["sql"].as_str().unwrap())?;
        let columns = statement.column_count();
        let mut cursor = statement.query([])?;
        let mut rows = Vec::new();
        while let Some(row) = cursor.next()? {
            let mut values = Vec::new();
            for index in 0..columns {
                values.push(match row.get_ref(index)? {
                    ValueRef::Null => json!({"kind":"null"}),
                    ValueRef::Integer(value) => json!({"kind":"integer","value":value.to_string()}),
                    ValueRef::Real(value) => json!({"kind":"real","bits":format!("{:x}",value.to_bits())}),
                    ValueRef::Text(value) => json!({"kind":"text","value":std::str::from_utf8(value).unwrap()}),
                    _ => panic!("The Decimal observer received an unexpected storage class"),
                });
            }
            rows.push(values);
        }
        Ok(json!({"name":input["name"],"rows":rows}))
    })();
    match result {
        Ok(value) => value,
        Err(Error::SqliteFailure(code, Some(message))) =>
            json!({"name":input["name"],"code":code.extended_code & 255,"error":message}),
        Err(Error::SqlInputError { error, msg, .. }) =>
            json!({"name":input["name"],"code":error.extended_code & 255,"error":msg}),
        Err(error) => panic!("Unexpected observer failure: {error}"),
    }
}

fn main() {
    for line in io::stdin().lock().lines() {
        let executor = SqliteMutationExecutor::from_connection(Connection::open_in_memory().unwrap());
        assert!(!executor.table_exists("absent_probe_table").unwrap());
        let connection = executor.connection();
        let connection = connection.lock().unwrap();
        let input: Value = serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}", observe(&connection, &input));
    }
}
