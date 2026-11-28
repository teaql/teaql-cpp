#include "../../tests/support/statistical_execution_8_2_0_fixture.hpp"
#include <teaql/data_service.hpp>
#include <teaql/runtime/log_formatter.hpp>
#include <teaql/sql/bindings.hpp>
#include <iostream>

using namespace teaql;
using namespace statistical_fixture;

namespace {
QueryRequest root(Memory memory, std::string_view comment = "Load schools") {
    auto body = query(memory, "School");
    body.comment(comment).purpose("Render dashboard");
    return std::move(QueryRequest::from_query(memory, body, true, false)).value();
}

void binding(Memory memory) {
    auto body = query(memory, "School");
    body.comment("Template-local comment");
    auto intent = QueryIntent::create(memory, "Trusted request", "Render dashboard");
    QueryRequest first(std::allocator_arg, Allocator(memory), body, intent.value());
    check(first.query.comment_text == "Trusted request" &&
              first.query.purpose_text == "Render dashboard" && !body.request_scope() &&
              body.comment_text == "Template-local comment",
          "request binding uses trusted root intent without changing a reusable body");
    auto preserved = QueryRequest::from_query(memory, first.query);
    check(preserved && preserved.value().request_scope() == first.request_scope(),
          "recapturing a bound query preserves its immutable invocation header");
    auto different_intent = QueryIntent::create(memory, "Another request", "Render dashboard");
    QueryRequest second(
        std::allocator_arg, Allocator(memory), first.query, different_intent.value());
    check(second.request_scope() != first.request_scope() &&
              !second.request_scope().parent_request() && first.comment() == "Trusted request",
          "a different supplied intent creates a fresh invocation");
}

void replacements(Memory memory) {
    auto first = root(memory);
    auto second = root(memory);
    auto foreign = first.with_query(second.query);
    check(!foreign && foreign.error().to_string(memory) == QueryScopeOwnerMismatch::message,
          "equal comments cannot authorize replacement by another invocation");
    auto own = first.query.clone(memory);
    own.limit(3);
    auto replaced = first.with_query(own);
    check(replaced && replaced.value().request_scope() == first.request_scope() &&
              replaced.value().capture_debug_query &&
              !replaced.value().capture_execution_metadata && first.query.slice != own.slice,
          "body replacement preserves request identity and flags without changing the source");
    auto unbound = query(memory, "School");
    auto rebound = first.with_query(unbound);
    check(rebound && rebound.value().request_scope() == first.request_scope(),
          "an unbound body can be explicitly installed in this invocation");
}

void derivation(Memory memory) {
    auto first = root(memory);
    auto child_body = query(memory, "Kind");
    child_body.comment("Read visible types");
    std::optional<QueryOperation> operation(
        QueryOperation::create(memory, QueryOperationKind::RelationSelect, "select_kind_with"));
    auto child = first.derive(child_body, "kind", operation);
    check(child && child.value().comment() == first.comment() &&
              child.value().request_scope().comment() == "Read visible types" &&
              child.value().query.comment_text == "Load schools" &&
              child.value().request_scope().root_request() == first.request_scope() &&
              child.value().request_scope().parent_request()->parent_request() &&
              *child.value().request_scope().parent_request()->parent_request() ==
                  first.request_scope(),
          "child ancestry keeps root intent, native operation and local request comment distinct");
    check(child.value().trace_chain.size() == first.trace_chain.size() + 1 &&
              child.value().trace_chain.back().kind == TraceKind::Relation &&
              child.value().trace_chain.back().comment == "School.kind" &&
              !child_body.request_scope(),
          "child derivation records one diagnostic relation without altering its template");
    auto alias = QueryOperation::create(memory, QueryOperationKind::NamedCount, "count_as");
    alias.with_alias("total\"\\schools\n");
    auto counted = first.derive_operation(first.query, alias);
    check(counted.request_scope().comment() == "count_as(\"total\\\"\\\\schools\\n\")" &&
              *counted.request_scope().parent_request() == first.request_scope() &&
              counted.trace_chain == first.trace_chain,
          "named count uses the canonical literal renderer without a fake relation");
    auto foreign = root(memory);
    check(first.derive(foreign.query, "schools").is_ok(),
          "explicit derivation may rebind a template captured by another invocation");
}

void admission(Memory memory) {
    auto body = query(memory, "School");
    body.purpose("Render dashboard");
    check(!QueryRequest::from_query(memory, body), "missing root comment is rejected");
    auto parent = root(memory);
    auto child = query(memory, "Kind");
    auto defaulted = parent.derive(child, "kind");
    check(defaulted && defaulted.value().request_scope().comment() == "load Kind",
          "an omitted child comment gets only the local default");
    for (const auto blank : {"", " \n ", "\xc2\x85"}) {
        child.comment(blank);
        check(!parent.derive(child, "kind"),
              "explicitly blank child comments cannot use the default");
    }
}

void copies(GlobalContext& global) {
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    QueryRequest* retained = nullptr;
    std::optional<QueryRequestScope> expired;
    {
        auto parent = root(memory);
        auto body = query(memory, "Kind");
        body.comment("A long child comment retained independently in the destination lifetime");
        auto child = parent.derive(body, "kind");
        expired.emplace(child.value().request_scope());
        retained = &global.make<QueryRequest>(child.value());
        auto copied_parent = detail::clone_in(global.memory_resource(), parent);
        check(retained->request_scope().root_request() == copied_parent.request_scope(),
              "independent destination copies preserve their shared logical root identity");
    }
    user_context->close();
    check(global.live_user_bytes() == 0 &&
              retained->request_scope().comment().starts_with("A long child") &&
              retained->query.memory_resource() == global.memory_resource(),
          "explicit destination data survives complete source arena reclamation");
    bool rejected = false;
    try {
        (void)expired->comment();
    } catch (const ReferenceError&) {
        rejected = true;
    }
    check(rejected, "a borrowed source request header fails after Context close");
}

SqlLogContext captured(Memory memory, std::string_view text) {
    auto parent = root(memory, text);
    auto body = query(memory, "Kind");
    body.comment(text);
    auto child = parent.derive(body, "kind");
    SqlBindings bindings(memory);
    bindings.capture_query_scope(parent.query);
    bindings.capture_query_scope(child.value().query);
    bindings.capture_query_scope(child.value().query);
    return bindings.log_context(memory, DatabaseKind::Sqlite);
}

void bindings(Memory memory) {
    auto old = captured(memory, "OLD-INVOCATION");
    auto parent = root(memory, "CURRENT-INVOCATION");
    auto child = parent.derive(query(memory, "Kind"), "kind");
    SqlBindings first(memory), second(memory);
    first.capture_query_scope(parent.query);
    second.capture_query_scope(child.value().query);
    first.append_bindings(second);
    auto current = first.rebind_log_context(memory, old);
    auto json = QueryRequestTraceNode::to_json_value(memory, *current.request_tree).dump(memory);
    check(json.find("CURRENT-INVOCATION") != String::npos &&
              json.find("OLD-INVOCATION") == String::npos,
          "binding merge and cache rebinding use exact current request identities");
    SqlBindings ordinary(memory);
    ordinary.capture_query_scope(parent.query);
    check(!ordinary.rebind_log_context(memory, old).request_tree,
          "a single participating request discards a cached tree");
    auto model = current.plan_template(memory);
    check(!model.request_tree && model.request_trace_chain.empty() &&
              model.intent_redactions.is_empty(),
          "plan templates omit transient request data before destination allocation");
}

SelectQuery nested_query(ExecutionFixture& fixture, std::string_view text) {
    auto memory = fixture.memory;
    auto parent = root(memory, text);
    auto body = query(memory, "Kind");
    body.project("id").filter(Expr::eq(memory, "ordinal", 1));
    auto child = parent.derive(body, "kind");
    auto outer = parent.query.clone(memory);
    outer.project("id").filter(
        Expr::in_subquery(memory, "kind_id", *fixture.lookup("Kind"), child.value().query, "id"));
    return outer;
}

void cache(ExecutionFixture& fixture) {
    for (auto text : {"OLD-CACHE-INVOCATION", "CURRENT-CACHE-INVOCATION"}) {
        auto source = nested_query(fixture, text);
        auto request = QueryRequest::from_query(fixture.memory, source, false, true);
        const auto& result =
            fixture.sql_executor.query(fixture.memory, std::move(request).value()).wait();
        check(result && result.value().rows.size() == 4 &&
                  result.value().metadata.sql_log.request_tree,
              "real SQLite execution retains participating requests through cached compilation");
        const auto& context = result.value().metadata.sql_log;
        auto tree = QueryRequestTraceNode::to_json_value(fixture.memory, *context.request_tree)
                        .dump(fixture.memory);
        check(tree.find(text) != String::npos &&
                  (text == std::string_view("OLD-CACHE-INVOCATION") ||
                   tree.find("OLD-CACHE-INVOCATION") == String::npos) &&
                  context.request_trace_chain.size() == 2 &&
                  context.request_trace_chain[1].comment == text,
              "reused SQL carries fresh current tree and separate business ancestry");
    }
}

void populations(ExecutionFixture& fixture) {
    auto parent = root(fixture.memory);
    auto scope = parent.request_scope().derive_operation(
        "Kind", QueryOperation::framework(fixture.memory, QueryOperationKind::Aggregate));
    auto child = scope.derive_child("Kind", "Read statistical types");
    auto types = query(fixture.memory, "Kind");
    types.group_by("label").count("types").with_request_scope(child.value());
    auto source = fixture.source(types);
    source.with_request_scope(parent.request_scope());
    auto request = QueryRequest::from_query(fixture.memory, source, false, true);
    const auto& result =
        fixture.sql_executor.query(fixture.memory, std::move(request).value()).wait();
    check(
        result && result.value().rows.size() == 1 && result.value().metadata.sql_log.request_tree &&
            result.value().metadata.sql_log.request_tree->size() == 4 &&
            result.value().metadata.sql_log.request_tree->back().detail == "Read statistical types",
        "real statistical SQL captures both independent population headers before physical execution");
}

void cursor(ExecutionFixture& fixture) {
    auto source = nested_query(fixture, "Observe cursor ancestry");
    Vector<ExecutionMetadata> events(fixture.memory);
    ExecutionObserver observer(
        std::allocator_arg, Allocator(fixture.memory), [&](const auto& metadata) {
            events.emplace_back(metadata);
        });
    auto request = QueryRequest::from_query(fixture.memory, source, false, true);
    auto& stream = fixture.sql_executor.query_stream_observed(
        fixture.memory, std::move(request).value(), 1, observer);
    const auto* next = stream.wait_next();
    check(next && *next, "a real native cursor delivers its first row");
    stream.cancel();
    check(
        events.size() == 1 &&
            events[0].sql_log.execution_outcome == SqlExecutionOutcome::Cancelled &&
            events[0].result_count == 1 && events[0].sql_log.request_tree &&
            events[0].sql_log.request_tree->size() == 4 &&
            events[0].sql_log.request_trace_chain[1].comment == "Observe cursor ancestry",
        "native cancellation delivers exact current tree and business ancestry after releasing the cursor");
    auto& transaction = fixture.sql_executor.begin(fixture.memory).wait().value().get();
    auto inside = QueryRequest::from_query(fixture.memory, source, false, true);
    const auto& result = transaction.query(fixture.memory, std::move(inside).value()).wait();
    check(result && result.value().rows.size() == 4 &&
              result.value().metadata.sql_log.request_tree == events[0].sql_log.request_tree,
          "transaction execution captures the same exact request identities after cursor cleanup");
    check(transaction.rollback(fixture.memory).wait().is_ok(),
          "transaction resources close after provenance delivery");
}

SqlLogEntry private_entry(Memory memory) {
    auto parent = root(memory);
    auto scope = parent.request_scope().derive_child("Kind PRIVATE-CANARY", "Read PRIVATE-CANARY");
    Vector<QueryRequestScope> scopes(memory);
    scopes.emplace_back(parent.request_scope());
    scopes.emplace_back(scope.value());
    SqlLogEntry entry(std::allocator_arg, Allocator(memory));
    entry.log_context.request_tree.emplace(QueryRequestTraceNode::from_scopes(memory, scopes));
    entry.log_context.request_tree->back().method.emplace("PRIVATE-CANARY", memory);
    entry.log_context.request_trace_chain = scope.value().trace_chain();
    entry.trace_chain = scope.value().trace_chain();
    entry.log_context.database_kind.emplace("sqlite", memory);
    entry.log_context.generated_sql = true;
    entry.log_context.parameter_policies = {SqlParameterLogPolicy::Masked};
    entry.sql = "SELECT id FROM school WHERE name = ?";
    entry.params.emplace_back("PRIVATE-CANARY");
    entry.comment.emplace("Load schools", memory);
    entry.purpose.emplace("Render dashboard", memory);
    entry.result_count = 1;
    entry.result_summary = "1 row";
    return entry;
}

void privacy(Memory memory, std::string_view mode) {
    auto raw = private_entry(memory);
    if (mode == "credentials") {
        raw.log_context.parameter_policies = {SqlParameterLogPolicy::Credential};
    } else if (mode == "render_failure") {
        raw.log_context.database_kind.emplace("unsupported", memory);
        raw.log_context.parameter_policies = {SqlParameterLogPolicy::Plain};
    }
    auto safe = detail::sql_entry_projection(memory, raw, mode == "credentials");
    auto tree =
        QueryRequestTraceNode::to_json_value(memory, *safe.log_context.request_tree).dump(memory);
    check(
        tree.find("PRIVATE-CANARY") == String::npos &&
            safe.log_context.request_tree->back().parent_id == 1 && !safe.trace_chain.empty() &&
            safe.trace_chain.back().comment == "Read [REDACTED]" &&
            safe.log_context.request_trace_chain.empty() &&
            raw.log_context.request_tree->back().detail == "Read PRIVATE-CANARY",
        "privacy projects the outer business chain, omits its duplicate and preserves raw data and topology");
    if (mode == "safe") {
        HumanReaderFormatter formatter;
        auto text = formatter.format_sql_log(memory, safe.trace_path, safe);
        check(text.find("requestTree=") != String::npos &&
                  text.find("PRIVATE-CANARY") == String::npos,
              "human output delivers the projected tree");
        auto debug = detail::sql_entry_projection(memory, raw, true);
        check(debug.log_context.request_tree->back().detail == "Read PRIVATE-CANARY" &&
                  detail::sql_entry_projection(memory, debug, false).log_context.request_tree ==
                      safe.log_context.request_tree,
              "explicit plaintext debug can be downgraded to the exact retained safe tree");
    } else if (mode == "tampering") {
        auto debug = detail::sql_entry_projection(memory, raw, true);
        debug.log_context.request_tree->back().detail = "NEW-UNBOUND-PRIVATE-CANARY";
        auto downgraded = detail::sql_entry_projection(memory, debug, false);
        const auto& node = downgraded.log_context.request_tree->back();
        check(node.detail == "[REDACTED]" && node.name == "[REDACTED]" &&
                  node.method == "[REDACTED]" && node.parent_id == 1,
              "changed request-tree text invalidates the private safe-projection fingerprint");
    }
}

void delivery(GlobalContext& global) {
    auto& buffer = global.make<UnifiedLogBuffer>();
    auto user_context = global.make_user_context();
    user_context->insert_resource(global, buffer);
    {
        auto memory = user_context->memory_resource();
        auto raw = private_entry(memory);
        ExecutionMetadata metadata(
            std::allocator_arg, Allocator(memory), DataServiceOperation::Query);
        metadata.backend = "sqlite";
        metadata.parameterized_query.emplace(raw.sql, memory);
        metadata.params = Vector<Value>(raw.params, memory);
        metadata.sql_log = detail::clone_in(memory, raw.log_context);
        metadata.trace_chain = TraceChain(raw.trace_chain, memory);
        metadata.result_count = 1;
        user_context->record_metadata_log(metadata);
    }
    user_context->close();
    check(buffer.entries.size() == 1 && global.live_user_bytes() == 0,
          "explicit Global log delivery survives complete source Context reclamation");
    const auto& saved = std::get<SqlLogEntry>(buffer.entries[0].payload);
    check(saved.log_context.request_tree &&
              saved.log_context.request_tree->back().detail == "Read [REDACTED]" &&
              saved.trace_chain.back().comment == "Read [REDACTED]" &&
              saved.log_context.request_tree->back().memory_resource() == global.memory_resource(),
          "retained logs contain destination-owned projected ancestry");
}
}

int main(int argc, char** argv) {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        check(argc == 2, "select one explicit query-request contract");
        GlobalContext global;
        const std::string_view name(argv[1]);
        if (name == "copies") {
            copies(global);
        } else if (name == "delivery") {
            delivery(global);
        } else {
            auto user_context = global.make_user_context();
            auto memory = user_context->memory_resource();
            if (name == "binding") {
                binding(memory);
            } else if (name == "replacements") {
                replacements(memory);
            } else if (name == "derivation") {
                derivation(memory);
            } else if (name == "admission") {
                admission(memory);
            } else if (name == "bindings") {
                bindings(memory);
            } else if (name == "cache") {
                ExecutionFixture fixture(*user_context);
                cache(fixture);
            } else if (name == "populations") {
                ExecutionFixture fixture(*user_context);
                populations(fixture);
            } else if (name == "cursor") {
                ExecutionFixture fixture(*user_context);
                cursor(fixture);
            } else {
                check(name == "safe" || name == "tampering" || name == "credentials" ||
                          name == "render_failure",
                      "unknown query-request contract");
                privacy(memory, name);
            }
        }
        std::pmr::set_default_resource(previous);
        std::cout << "Query request contract passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
