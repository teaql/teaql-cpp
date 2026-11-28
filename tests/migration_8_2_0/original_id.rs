//! Component-only execution of the exact original ID module.
//! The error carrier supplies the IdGeneration variant used by that module;
//! these checks compare payloads, not the complete RuntimeError formatting SPI.

#[derive(Debug)]
pub enum RuntimeError {
    IdGeneration(String),
}

#[allow(dead_code)]
mod original {
    include!(concat!(
        env!("TEAQL_RUST_REFERENCE"),
        "/teaql-runtime/src/id.rs"
    ));
}

use original::{AtomicCounterIdGenerator, InternalIdGenerator};
use std::sync::{Arc, Barrier};

fn exhausted(result: Result<u64, RuntimeError>) {
    match result {
        Err(RuntimeError::IdGeneration(message)) => {
            assert_eq!(message, "internal ID counter exhausted");
        }
        other => panic!("Expected a persistent exhaustion error, received {other:?}"),
    }
}

#[test]
fn final_nonzero_id_then_persistent_failure() {
    let generator = AtomicCounterIdGenerator::new(u64::MAX - 1);
    assert_eq!(generator.generate_id("Order").unwrap(), u64::MAX);
    for _ in 0..3 {
        exhausted(generator.generate_id("Order"));
        generator.ensure_floor("Other", 1).unwrap();
    }
    assert_eq!(
        format!("{generator:?}"),
        "AtomicCounterIdGenerator { counter: 18446744073709551615 }"
    );
}

#[test]
fn initially_exhausted_counter_cannot_rewind() {
    let generator = AtomicCounterIdGenerator::new(u64::MAX);
    generator.ensure_floor("Order", 0).unwrap();
    exhausted(generator.generate_id("Order"));
    exhausted(generator.generate_id("Other"));
}

#[test]
fn default_zero_start_and_reservation_floors() {
    assert_eq!(
        AtomicCounterIdGenerator::default().generate_id("Order").unwrap(),
        1001
    );
    let generator = AtomicCounterIdGenerator::new(0);
    assert_eq!(generator.generate_id("Order").unwrap(), 1);
    generator.ensure_floor("Order", 100).unwrap();
    assert_eq!(generator.generate_id("Other").unwrap(), 101);
    generator.ensure_floor("Order", 2).unwrap();
    assert_eq!(generator.generate_id("Order").unwrap(), 102);
}

#[test]
fn concurrent_last_ids_are_unique_and_exhaustion_is_stable() {
    const WORKERS: usize = 6;
    const CALLS: usize = 24;
    const REMAINING: usize = 17;
    let generator = Arc::new(AtomicCounterIdGenerator::new(u64::MAX - REMAINING as u64));
    let start = Arc::new(Barrier::new(WORKERS));
    let mut threads = Vec::new();
    for _ in 0..WORKERS {
        let generator = generator.clone();
        let start = start.clone();
        threads.push(std::thread::spawn(move || {
            let mut values = Vec::new();
            let mut errors = 0;
            start.wait();
            for _ in 0..CALLS {
                match generator.generate_id("Order") {
                    Ok(value) => values.push(value),
                    error => {
                        exhausted(error);
                        errors += 1;
                    }
                }
            }
            (values, errors)
        }));
    }
    let mut values = Vec::new();
    let mut errors = 0;
    for thread in threads {
        let (mut found, failures) = thread.join().unwrap();
        values.append(&mut found);
        errors += failures;
    }
    values.sort_unstable();
    assert_eq!(values.len(), REMAINING);
    assert_eq!(errors, WORKERS * CALLS - REMAINING);
    for (index, value) in values.iter().enumerate() {
        assert_eq!(*value, u64::MAX - REMAINING as u64 + index as u64 + 1);
    }
    exhausted(generator.generate_id("Order"));
}
