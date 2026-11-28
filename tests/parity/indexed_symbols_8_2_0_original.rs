use symbol::{EntitySymbols, EntityTypeId, FieldSlot, ModelSymbols, RelationSlot};
use std::collections::HashSet;
use std::fmt::Debug;
use std::hash::{DefaultHasher, Hash, Hasher};

include!(env!("TEAQL_SYMBOL_CASES"));

fn string(value: &str) -> String {
    let mut output = String::from("\"");
    for ch in value.chars() {
        match ch {
            '"' => output.push_str("\\\""),
            '\\' => output.push_str("\\\\"),
            ch if ch <= '\u{1f}' => output.push_str(&format!("\\u{:04x}", ch as u32)),
            ch => output.push(ch),
        }
    }
    output.push('"');
    output
}

fn array(values: impl IntoIterator<Item = String>) -> String {
    format!("[{}]", values.into_iter().collect::<Vec<_>>().join(","))
}

fn optional(value: Option<&str>) -> String {
    value.map(string).unwrap_or_else(|| "null".to_owned())
}

fn diagnostic(value: &impl Debug) -> String {
    array([string(&format!("{value:?}")), string(&format!("{value:#?}"))])
}

fn id_properties<T: Copy + Eq + Ord + Hash>(first: T, last: T) -> String {
    let copy = first;
    let mut first_hash = DefaultHasher::new();
    first.hash(&mut first_hash);
    let mut copy_hash = DefaultHasher::new();
    copy.hash(&mut copy_hash);
    let identities = HashSet::from([first, copy, last]);
    format!("[{},{},{},{}]", first == copy, first < last, first_hash.finish() == copy_hash.finish(), identities.len())
}

fn main() {
    for case in CASES {
        let value = case.symbols;
        let mut fields = Vec::<(&str, String)>::new();
        fields.push(("case", string(case.label)));
        fields.push(("input", format!("{{\"entities\":{},\"entity\":{},\"fields\":{},\"relations\":{},\"queries\":{}}}",
            array(value.model.entities.iter().map(|x| string(x))), value.entity.0,
            array(value.fields.iter().map(|x| string(x))), array(value.relations.iter().map(|x| string(x))),
            array(case.queries.iter().map(|x| string(x))))));
        fields.push(("name", optional(value.name())));
        fields.push(("validation", optional(value.validate().err())));
        fields.push(("field_access", array(SLOTS.iter().map(|x| optional(value.field(FieldSlot(*x)))))));
        fields.push(("relation_access", array(SLOTS.iter().map(|x| optional(value.relation(RelationSlot(*x)))))));
        fields.push(("field_lookup", array(case.queries.iter().map(|x| value.slot(x).map(|n| n.0.to_string()).unwrap_or_else(|| "null".to_owned())))));
        fields.push(("relation_lookup", array(case.queries.iter().map(|x| value.relation_slot(x).map(|n| n.0.to_string()).unwrap_or_else(|| "null".to_owned())))));
        fields.push(("model_debug", diagnostic(value.model)));
        fields.push(("entity_debug", diagnostic(value)));
        fields.push(("integer_debug", array(INTEGERS.iter().map(|x| array([
            diagnostic(&EntityTypeId(*x)), diagnostic(&FieldSlot(*x)), diagnostic(&RelationSlot(*x))])))));
        fields.push(("same_layout_self", value.same_layout(value).to_string()));
        fields.push(("same_layout_duplicate", value.same_layout(case.duplicate).to_string()));
        fields.push(("same_layout_foreign", value.same_layout(case.foreign).to_string()));
        fields.push(("same_layout_repeated", value.same_layout(case.repeated).to_string()));
        fields.push(("equals_self", (value == value).to_string()));
        fields.push(("equals_duplicate", (value == case.duplicate).to_string()));
        fields.push(("id_properties", array([
            id_properties(EntityTypeId(0), EntityTypeId(u32::MAX)),
            id_properties(FieldSlot(0), FieldSlot(u32::MAX)),
            id_properties(RelationSlot(0), RelationSlot(u32::MAX))])));
        println!("{{{}}}", fields.into_iter().map(|(key, value)| format!("{}:{}", string(key), value)).collect::<Vec<_>>().join(","));
    }
}
