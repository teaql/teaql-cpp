#include <teaql/core/request_tree.hpp>
#include <teaql/core/detail/query_provenance.hpp>
#include <teaql/sql/detail/query_plan.hpp>
#include <teaql/runtime/context.hpp>
#include <iostream>

using namespace teaql;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

QueryRequestScope root(Memory memory) {
    auto intent = QueryIntent::create(memory, "Load schools", "Render the dashboard");
    return QueryRequestScope::root(memory, "School", intent.value());
}

void operations(Memory memory) {
    for (auto kind : {QueryOperationKind::NamedCount,
                      QueryOperationKind::Facet,
                      QueryOperationKind::RelationCount,
                      QueryOperationKind::RelationSelect,
                      QueryOperationKind::Aggregate,
                      QueryOperationKind::Pagination}) {
        auto framework = QueryOperation::framework(memory, kind);
        check(!framework.method() && framework.comment().starts_with("framework: "),
              "framework operations retain their explicit kind");
        auto native = QueryOperation::create(memory, kind, "countOrderLines2");
        check(native.method() == "countOrderLines2" &&
                  native.comment() == (kind == QueryOperationKind::RelationSelect
                                           ? "countOrderLines2(...)"
                                           : "countOrderLines2()"),
              "operation comments retain the exact supplied native identifier");
        native.with_alias("alias\n\"quoted\"").with_relation("order_lines");
        check(native.comment() == "countOrderLines2(\"alias\\n\\\"quoted\\\"\")",
              "native alias formatting uses language diagnostic string escapes");
    }
    for (auto name : {"", "9count", "with-name", "method()", "order.lines", "x y", "方法"}) {
        bool rejected = false;
        try {
            (void)QueryOperation::create(memory, QueryOperationKind::Aggregate, name);
        } catch (const std::invalid_argument& error) {
            rejected = std::string_view(error.what()).starts_with("QUERY_OPERATION_INVALID:");
        }
        check(rejected, "invalid native identifiers fail unconditionally");
    }
    auto valid = QueryOperation::create(memory, QueryOperationKind::Aggregate, "_sum2");
    check(valid.method() == "_sum2", "ASCII underscore identifiers are valid");
}

void scopes(Memory memory) {
    auto request = root(memory);
    auto operation = QueryOperation::framework(memory, QueryOperationKind::Aggregate);
    operation.with_relation("kind");
    auto intermediate = request.derive_operation("Kind", operation);
    auto child = intermediate.derive_child("Kind", "Restrict kinds");
    check(child && child.value().comment() == "Restrict kinds" &&
              child.value().purpose() == "Render the dashboard" &&
              child.value().intent().comment() == "Load schools",
          "local request comments do not replace the immutable root intent");
    check(child.value().parent_request() && *child.value().parent_request() == intermediate &&
              child.value().root_request() == request &&
              intermediate.operation()->relation() == "kind" && !child.value().operation(),
          "child and operation headers retain their distinct responsibilities");
    check(&child.value().intent() == &request.intent(),
          "same-Context derived headers share immutable root intent");
    auto default_child = request.derive_child("Kind");
    check(default_child && default_child.value().comment() == "load Kind",
          "missing local comments receive the source default");
    for (auto blank : {"", " \t\n", "\xe3\x80\x80"}) {
        auto invalid = request.derive_child("Kind", blank);
        check(!invalid && invalid.error().code() == "REQUEST_COMMENT_REQUIRED",
              "explicit blank local comments are rejected, including Unicode whitespace");
    }
}

void identities(Memory memory) {
    auto request = root(memory);
    auto another = root(memory);
    check(!(request == another), "equal root text never merges actual request identities");
    auto left = request.derive_child("Kind", "Same local comment");
    auto right = request.derive_child("Kind", "Same local comment");
    check(!(left.value() == right.value()), "siblings with equal text remain distinct");
    QueryRequestScope copied(std::allocator_arg, Allocator(memory), left.value());
    check(copied == left.value() && copied.parent_request() && *copied.parent_request() == request,
          "ordinary same-Context copies retain request identity and parentage");
    Vector<QueryRequestScope> repeated(memory);
    repeated.emplace_back(request);
    repeated.emplace_back(request);
    check(QueryRequestTraceNode::from_scopes(memory, {}).empty() &&
              QueryRequestTraceNode::from_scopes(memory, std::span(repeated).first(1)).empty() &&
              QueryRequestTraceNode::from_scopes(memory, repeated).empty(),
          "single request traces do not create a redundant request tree");
}

void tree(Memory memory) {
    auto request = root(memory);
    auto left = request.derive_child("Kind", "Same local comment");
    auto right = request.derive_child("Kind", "Same local comment");
    Vector<QueryRequestScope> scopes(memory);
    scopes.emplace_back(left.value());
    scopes.emplace_back(right.value());
    scopes.emplace_back(request);
    scopes.emplace_back(left.value());
    auto nodes = QueryRequestTraceNode::from_scopes(memory, scopes);
    check(nodes.size() == 4 && nodes[0].kind == TraceKind::Purpose && !nodes[0].parent_id &&
              nodes[1].parent_id == 0 && nodes[2].parent_id == 1 && nodes[3].parent_id == 1,
          "request tree emits ancestry before children without false sibling ancestry");
    auto serialized = QueryRequestTraceNode::to_json_value(memory, nodes);
    check(serialized.dump(memory).find("parentId") != String::npos,
          "request tree exposes the canonical serialization keys");
    auto different = root(memory);
    scopes.clear();
    scopes.emplace_back(request);
    scopes.emplace_back(different);
    nodes = QueryRequestTraceNode::from_scopes(memory, scopes);
    check(nodes.size() == 4 && !nodes[0].parent_id && !nodes[2].parent_id,
          "identical root text retains two separate purpose roots");
}

void diagnostics(Memory memory) {
    auto request = root(memory);
    auto operation = QueryOperation::create(memory, QueryOperationKind::Facet, "facetOrderLines");
    operation.with_alias("PRIVATE-ALIAS-CANARY").with_relation("PRIVATE-RELATION-CANARY");
    auto operation_scope = request.derive_operation("Kind", operation);
    auto child = operation_scope.derive_child("Kind", "PRIVATE-COMMENT-CANARY");
    auto text = debug_string(memory, operation);
    auto scope_text = debug_string(memory, child.value());
    check(text.find("facetOrderLines") != String::npos && text.find("PRIVATE-") == String::npos &&
              scope_text.find("PRIVATE-") == String::npos,
          "safe Debug shapes omit aliases, relation names and request text");
    auto trace = child.value().trace_chain();
    check(trace.size() == 4 && trace[0].kind == TraceKind::Purpose &&
              trace[1].comment == "Load schools" && trace[2].comment == operation.comment() &&
              trace[3].comment == "PRIVATE-COMMENT-CANARY",
          "trace chains retain actual local intent in ancestry order for later privacy projection");
    Vector<QueryRequestScope> scopes(memory);
    scopes.emplace_back(child.value());
    scopes.emplace_back(request);
    auto nodes = QueryRequestTraceNode::from_scopes(memory, scopes);
    check(nodes.size() == 4 && nodes[2].method == "facetOrderLines" && !nodes[3].method,
          "native identifiers belong to operation nodes, independently of local child comments");
}

void ownership(GlobalContext& global) {
    const auto baseline = global.live_user_bytes();
    auto user_context = global.make_user_context();
    std::optional<QueryRequestScope> expired;
    Ref<QueryRequestScope> retained_left, retained_right;
    {
        auto memory = user_context->memory_resource();
        auto intent = QueryIntent::create(
            memory,
            "A long comment whose owned storage must survive its original Context through an explicit copy",
            "A long purpose whose storage belongs to the explicitly selected destination Context");
        auto request = QueryRequestScope::root(memory, "School", intent.value());
        auto left = request.derive_child("Kind", "Left request");
        auto right = request.derive_child("Kind", "Right request");
        retained_left = user_context->make_global<QueryRequestScope>(left.value());
        retained_right = user_context->make_global<QueryRequestScope>(right.value());
        expired.emplace(left.value());
        check(user_context->get(retained_left) == left.value(),
              "explicit destination copies preserve logical request identity");
    }
    user_context->close();
    bool rejected = false;
    try {
        (void)expired->comment();
    } catch (const ReferenceError& error) {
        rejected = error.kind() == ReferenceError::Kind::Closed;
    }
    check(rejected && global.live_user_bytes() == baseline,
          "ordinary scope copies do not prolong a closed Context or its arena blocks");
    auto next_user_context = global.make_user_context();
    const auto& left = next_user_context->get(next_user_context->rebind_global(retained_left));
    const auto& right = next_user_context->get(next_user_context->rebind_global(retained_right));
    check(
        left.comment() == "Left request" && right.comment() == "Right request" &&
            left.root_request() == right.root_request(),
        "independently copied children retain common logical parent identity after source reclamation");
    Vector<QueryRequestScope> scopes(global.memory_resource());
    scopes.emplace_back(left);
    scopes.emplace_back(right);
    auto nodes = QueryRequestTraceNode::from_scopes(global.memory_resource(), scopes);
    check(nodes.size() == 4, "cross-domain copies do not invent duplicate parent nodes");
}

void query_provenance(Memory memory) {
    auto scope = root(memory);
    SelectQuery source(std::allocator_arg, Allocator(memory), "School");
    source.with_request_scope(scope);
    auto copy = source.clone(memory);
    check(copy == source && copy.request_scope() && *copy.request_scope() == scope,
          "query copies share immutable request identity");
    copy.clear_request_scope();
    check(source.request_scope() && !copy.request_scope() && copy.comment_text == "Load schools" &&
              copy.purpose_text == "Render the dashboard",
          "clearing private provenance isolates copies without discarding business intent");
    detail::QueryProvenanceAccess::mark_navigation_origin(source, "kind");
    copy = source.clone(memory);
    copy.clear_request_scope();
    check(detail::QueryProvenanceAccess::navigation_origin(copy) == "kind" &&
              source.request_scope(),
          "clearing request scope preserves independent navigation provenance");
    auto child = scope.derive_child("Kind", "Local child");
    copy.with_request_scope(child.value());
    check(copy.request_scope()->parent_request() && *source.request_scope() == scope &&
              copy.comment_text == "Load schools" &&
              copy.request_scope()->comment() == "Local child",
          "request-scope binding keeps root intent and actual local request comments distinct");
}

void cache_keys(GlobalContext& global) {
    auto user_context = global.make_user_context();
    Ref<SelectQuery> retained;
    {
        auto memory = user_context->memory_resource();
        auto scope = root(memory);
        SelectQuery selected(std::allocator_arg, Allocator(memory), "School");
        selected.with_request_scope(scope);
        SelectQuery nested(std::allocator_arg, Allocator(memory), "Kind");
        auto child = scope.derive_child("Kind", "Private child request");
        nested.project("id").with_request_scope(child.value());
        EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), "Kind");
        descriptor.property("id", DataType::I64).id();
        selected.filter(Expr::in_subquery(memory, "id", descriptor, nested, "id"));
        auto key = detail::select_plan_key(global.memory_resource(), selected);
        check(!key.request_scope() && !key.predicate->subquery_data->query.request_scope() &&
                  selected.request_scope() &&
                  selected.predicate->subquery_data->query.request_scope(),
              "normalization clears execution headers before cross-domain cache retention");
        retained = user_context->make_global<SelectQuery>(key);
    }
    user_context->close();
    auto next_user_context = global.make_user_context();
    const auto& key = next_user_context->get(next_user_context->rebind_global(retained));
    check(!key.request_scope() && !key.predicate->subquery_data->query.request_scope(),
          "normalized cached query shapes survive without retaining source request headers");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    try {
        check(argc == 2, "select one request-tree contract");
        const std::string_view name(argv[1]);
        auto memory = user_context->memory_resource();
        if (name == "operations") {
            operations(memory);
        } else if (name == "scopes") {
            scopes(memory);
        } else if (name == "identities") {
            identities(memory);
        } else if (name == "tree") {
            tree(memory);
        } else if (name == "diagnostics") {
            diagnostics(memory);
        } else if (name == "ownership") {
            ownership(global);
        } else if (name == "provenance") {
            query_provenance(memory);
        } else if (name == "cache_keys") {
            cache_keys(global);
        } else {
            throw std::runtime_error("unknown request-tree contract");
        }
        std::cout << name << " passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
