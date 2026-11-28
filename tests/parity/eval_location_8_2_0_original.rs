//! Observe only public Core location and diagnostic APIs in the unchanged reference.
use serde_json::{json, Value};
use teaql_core::eval_location::{ExpressionPath, NotLoadedDiagnostic};
use teaql_core::object_location::JsonFieldNamingProfile as Profile;

fn path(case: usize) -> ExpressionPath {
    let root = ExpressionPath::root("E::node(<root>)");
    match case {
        0 => ExpressionPath::default(),
        1 => root,
        2 => root.member("school_type").member("user_url"),
        3 => root.member_as("school_type", "readSchoolType"),
        4 => root.member_as("a~/b.c", "safeField").element(2),
        5 => root.member("ß_key").member("").member("é_name"),
        6 => {
            let mut p = root.member("root_field");
            for i in 0..12 { p = p.element(i); }
            p
        },
        7 => root.member("order_items").element(0).member("unit_price"),
        8 => root.element(4_294_967_295),
        9 => root.member("order_items").first().member_as("school_type", "readType"),
        10 => {
            let mut p = root.member("parent"); p.mark_missing();
            let mut p = p.member("parent").member("user_url"); p.mark_missing(); p
        },
        11 => { let mut p = root.element(12); p.mark_missing(); p.member("name") },
        12 => {
            let mut p = root.member("order_items"); p.mark_missing(); p.operation("size()")
        },
        13 => root.member("unmarked").element(2).member("leaf"),
        14 => { let mut p = root.operation("size()"); p.mark_missing(); p.member("leaf") },
        15 => root.member("items[2].name").member("a/b~c"),
        16 => { let mut p = ExpressionPath::default(); p.mark_missing(); p.member("after_empty") },
        17 => {
            let mut p = root.member("first_missing"); p.mark_missing();
            let mut p = p.first().operation("size()").member("later_missing"); p.mark_missing(); p
        },
        _ => unreachable!(),
    }
}

fn main() {
    let mut observations = Vec::<Value>::new();
    for case in 0..18 {
        let original = path(case);
        let mut marked = original.clone(); marked.mark_missing();
        for (phase, p) in [("original", &original), ("marked", &marked)] {
            for (profile_name, profile) in [("camelCase", Profile::CamelCase),
                ("snake_case", Profile::SnakeCase), ("PascalCase", Profile::PascalCase)] {
                for mode in ["path", "direct"] {
                    let diagnostic = if mode == "path" {
                        NotLoadedDiagnostic::from_path(p, "fallback_member", "eval()")
                    } else { NotLoadedDiagnostic::new(p.location(), "fallback_member") }
                    .with_profile(profile);
                    observations.push(json!({
                        "id": format!("{case}/{phase}/{profile_name}/{mode}"),
                        "modelPath": p.location().model_path(),
                        "failurePath": p.failure_location().model_path(),
                        "missingMember": p.missing_member(),
                        "original": p.render(false), "broken": p.render(true),
                        "sibling": original.render(true),
                        "human": diagnostic.to_string(), "wire": diagnostic.to_wire(),
                        "overrideWire": diagnostic.to_wire_with(Profile::SnakeCase)
                    }));
                }
            }
        }
    }
    println!("{}", serde_json::to_string(&observations).unwrap());
}
