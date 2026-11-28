//! Component-only strict/legacy traversal assertions against unmodified Rust 8.2.0.
use teaql_core::{EntityJsonTraversal, EntityJsonTraversalError as Error};

#[test]
fn legacy_cycles_and_hard_cap_remain_path_local() {
    let mut traversal = EntityJsonTraversal::default();
    assert!(!traversal.is_strict_wire());
    assert!(traversal.enter("Node", 1));
    assert!(!traversal.enter("Node", 1));
    assert_eq!(traversal.failure(), None);
    traversal.leave();
    traversal.leave();
    for index in 0..129 {
        assert_eq!(traversal.enter("Deep", index), index < 128);
    }
    for _ in 0..129 {
        traversal.leave();
    }
    traversal.leave();
    assert!(traversal.enter("Node", 1));
    assert_eq!(traversal.failure(), None);
}

#[test]
fn strict_identity_and_failure_persist_after_leaving() {
    let mut traversal = EntityJsonTraversal::for_strict_wire(10, 10);
    assert!(traversal.is_strict_wire());
    assert!(traversal.enter("ParentView", 7));
    assert!(traversal.enter("ChildView", 7));
    assert!(!traversal.enter("ParentView", 7));
    assert_eq!(traversal.failure(), Some(Error::Cycle));
    for _ in 0..3 {
        traversal.leave();
    }
    assert!(!traversal.enter("Unrelated", 9));
    assert_eq!(traversal.failure(), Some(Error::Cycle));
}

#[test]
fn depth_node_count_and_limit_precedence() {
    let mut depth = EntityJsonTraversal::for_strict_wire(1, 100);
    assert!(depth.enter("Root", 1));
    assert!(!depth.enter("Child", 2));
    assert_eq!(depth.failure(), Some(Error::Limit));
    let mut zero = EntityJsonTraversal::for_strict_wire(0, 100);
    assert!(!zero.enter("Root", 1));
    assert_eq!(zero.failure(), Some(Error::Limit));
    let mut nodes = EntityJsonTraversal::for_strict_wire(10, 2);
    for index in 0..2 {
        assert!(nodes.enter("Sibling", index));
        nodes.leave();
    }
    assert!(!nodes.enter("Sibling", 2));
    assert_eq!(nodes.failure(), Some(Error::Limit));
    let mut both = EntityJsonTraversal::for_strict_wire(10, 1);
    assert!(both.enter("Root", 1));
    assert!(!both.enter("Root", 1));
    assert_eq!(both.failure(), Some(Error::Limit));
}

#[test]
fn explicit_collision_and_later_limit_follow_source_precedence() {
    let mut traversal = EntityJsonTraversal::for_strict_wire(1, 100);
    traversal.reject_dynamic_property_collision();
    assert_eq!(traversal.failure(), Some(Error::DynamicPropertyCollision));
    assert!(!traversal.enter("Root", 1));
    assert!(!traversal.enter("Child", 2));
    assert_eq!(traversal.failure(), Some(Error::Limit));
    let mut legacy = EntityJsonTraversal::default();
    legacy.reject_dynamic_property_collision();
    assert!(!legacy.enter("Root", 1));
    assert_eq!(legacy.failure(), Some(Error::DynamicPropertyCollision));
}
