#include "../parity/fixture_value.hpp"
#include <teaql/data_service.hpp>
#include <teaql/sql/dialect.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <teaql/runtime/context.hpp>
#include <algorithm>
#include <iostream>

namespace {
std::string_view option(const Json& input, std::string_view key, std::string_view fallback = {}) {
    auto* value = optional(input, key);
    return value ? text(*value) : fallback;
}

bool flag(const Json& input, std::string_view key, bool fallback = false) {
    auto* value = optional(input, key);
    if (!value) {
        return fallback;
    }
    if (auto* boolean = std::get_if<bool>(&value->data)) {
        return *boolean;
    }
    throw std::invalid_argument("Boolean request-observer input required");
}

class Dialect final : public SqlDialect {
    DatabaseKind kind() const override {
        return DatabaseKind::Sqlite;
    }

    String quote_ident(Memory memory, std::string_view name) const override {
        return quote_identifier_if_needed(memory, name, '"');
    }

    String placeholder(Memory memory, std::size_t) const override {
        return String("?", memory);
    }
};

Json observe(Memory memory, const Json& input) {
    auto output = detail::model_json(memory);
    auto intent = QueryIntent::create(memory,
                                      option(input, "comment", "Load schools"),
                                      option(input, "purpose", "Render dashboard"));
    if (!intent) {
        detail::model_put(output, "error", intent.error().code());
        return output;
    }
    constexpr std::string_view kinds[]{
        "NamedCount", "Facet", "RelationCount", "RelationSelect", "Aggregate", "Pagination"};
    auto name = option(input, "kind", "Aggregate");
    auto found = std::find(std::begin(kinds), std::end(kinds), name);
    if (found == std::end(kinds)) {
        throw std::invalid_argument("Unknown operation input");
    }
    auto kind = QueryOperationKind(found - std::begin(kinds));
    auto operation = QueryOperation::framework(memory, kind);
    try {
        if (const auto* method = optional(input, "method")) {
            operation = QueryOperation::create(memory, kind, text(*method));
        }
    } catch (const std::invalid_argument&) {
        detail::model_put(output, "error", "QUERY_OPERATION_INVALID");
        return output;
    }
    if (const auto* alias = optional(input, "alias")) {
        operation.with_alias(text(*alias));
    }
    if (const auto* relation = optional(input, "relation")) {
        operation.with_relation(text(*relation));
    }
    SelectQuery source(std::allocator_arg, Allocator(memory), "School");
    source.comment("Template-local comment");
    QueryRequest parent(std::allocator_arg,
                        Allocator(memory),
                        source,
                        intent.value(),
                        flag(input, "debug"),
                        flag(input, "metadata", true));
    QueryRequest foreign(std::allocator_arg, Allocator(memory), source, intent.value());
    SelectQuery child_body(std::allocator_arg, Allocator(memory), "Kind");
    if (const auto* local = optional(input, "local_comment")) {
        child_body.comment(text(*local));
    }
    const auto action = option(input, "action", "root");
    auto selected = [&]() -> Result<QueryRequest, RequestIntentError> {
        using Output = Result<QueryRequest, RequestIntentError>;
        if (action == "derive" || action == "recapture") {
            std::optional<QueryOperation> supplied;
            if (flag(input, "supplied_operation")) {
                supplied.emplace(detail::clone_in(memory, operation));
            }
            auto child = parent.derive(child_body, "kind", supplied);
            if (!child || action == "derive") {
                return child;
            }
            return QueryRequest::from_query(memory, child.value().query);
        }
        if (action == "operation") {
            return Output::ok(memory, parent.derive_operation(child_body, operation));
        }
        if (action == "rebind_intent") {
            auto replaced =
                QueryIntent::create(memory, "Replacement intent", intent.value().purpose());
            return Output::ok(
                memory,
                QueryRequest(
                    std::allocator_arg, Allocator(memory), parent.query, replaced.value()));
        }
        if (action != "root") {
            throw std::invalid_argument("Unknown request-observer action");
        }
        return Output::ok(memory, detail::clone_in(memory, parent));
    }();
    if (!selected) {
        detail::model_put(output, "error", selected.error().code());
        return output;
    }
    const auto& request = selected.value();
    auto replaced = request.query.clone(memory);
    replaced.limit(7);
    auto own = request.with_query(replaced);
    auto recaptured = QueryRequest::from_query(memory, request.query);
    EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), "School");
    descriptor.property("id", DataType::I64).id();
    EntityDescriptor child_descriptor(std::allocator_arg, Allocator(memory), request.query.entity);
    child_descriptor.property("id", DataType::I64).id();
    auto child_selected = request.query.clone(memory);
    child_selected.project("id");
    auto body = parent.query.clone(memory);
    body.project("id").filter(
        Expr::in_subquery(memory, "id", child_descriptor, child_selected, "id"));
    Dialect dialect;
    auto compiled = dialect.compile_select(memory, descriptor, body);
    Json::Array chain(memory);
    for (const auto& node : request.business_trace_chain()) {
        auto item = detail::model_json(memory);
        detail::model_put(item, "kind", debug_string(memory, node.kind));
        detail::model_put(item, "name", node.entity_type);
        detail::model_put(item, "detail", node.comment);
        chain.emplace_back(std::move(item));
    }
    detail::model_put(output, "comment", request.comment());
    detail::model_put(output, "purpose", request.purpose());
    detail::model_put(output, "body_comment", *request.query.comment_text);
    detail::model_put(output, "body_purpose", *request.query.purpose_text);
    detail::model_put(output, "scope_comment", request.request_scope().comment());
    detail::model_put(output, "scope_name", request.request_scope().request_name());
    detail::model_put(output, "scope_debug", debug_string(memory, request.request_scope()));
    detail::model_put(
        output, "root_matches", request.request_scope().root_request() == parent.request_scope());
    detail::model_put(output,
                      "own_replacement_same_scope",
                      own.value().request_scope() == request.request_scope());
    detail::model_put(output,
                      "recapture_same_scope",
                      recaptured.value().request_scope() == request.request_scope());
    detail::model_put(output, "foreign_rejected", request.with_query(foreign.query).is_err());
    detail::model_put(output, "template_unbound", !source.request_scope() && !source.purpose_text);
    detail::model_put(
        output,
        "diagnostic_relations",
        std::count_if(request.trace_chain.begin(), request.trace_chain.end(), [](const auto& node) {
            return node.kind == TraceKind::Relation;
        }));
    detail::model_put(output, "debug", request.capture_debug_query);
    detail::model_put(output, "metadata", request.capture_execution_metadata);
    detail::model_put(output, "chain", chain);
    detail::model_put(
        output,
        "tree",
        compiled.log_context.request_tree
            ? QueryRequestTraceNode::to_json_value(memory, *compiled.log_context.request_tree)
            : Json(memory));
    return output;
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    try {
        for (std::string line; std::getline(std::cin, line);) {
            auto user_context = global.make_user_context();
            auto memory = user_context->memory_resource();
            auto input = Json::parse(memory, line);
            if (!input) {
                throw std::invalid_argument("Invalid query-request input");
            }
            std::cout << observe(memory, *input).dump(memory) << '\n';
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
