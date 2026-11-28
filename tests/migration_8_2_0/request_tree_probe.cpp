#include "../parity/fixture_value.hpp"
#include <teaql/core/request_tree.hpp>
#include <teaql/core/query.hpp>
#include <teaql/core/query_debug.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <teaql/runtime/context.hpp>
#include <iostream>

namespace {
std::string_view option(const Json& input, std::string_view name, std::string_view fallback = {}) {
    auto* value = optional(input, name);
    return value ? text(*value) : fallback;
}

Json observe(Memory memory, const Json& input) {
    auto output = detail::model_json(memory);
    auto intent = QueryIntent::create(memory,
                                      option(input, "comment", "Load schools"),
                                      option(input, "purpose", "Render the dashboard"));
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
    auto root = QueryRequestScope::root(memory, "School", intent.value());
    Vector<QueryRequestScope> scopes(memory);
    auto leaf = root;
    const auto shape = option(input, "shape", "siblings");
    auto add_child = [&](const QueryRequestScope& parent) {
        auto local = optional(input, "local_comment");
        return parent.derive_child(
            "Kind", local ? std::optional<std::string_view>(text(*local)) : std::nullopt);
    };
    if (shape == "none") {
    } else if (shape == "one") {
        scopes.emplace_back(root);
    } else if (shape == "repeated") {
        scopes.emplace_back(root);
        scopes.emplace_back(root);
    } else if (shape == "separate_roots") {
        scopes.emplace_back(root);
        leaf = QueryRequestScope::root(memory, "School", intent.value());
        scopes.emplace_back(leaf);
    } else if (shape == "nested") {
        const auto* depth = optional(input, "depth");
        auto count = depth ? detail::model_integer<std::uint32_t>(*depth, "depth") : 2;
        for (std::uint32_t index = 0; index < count; ++index) {
            auto parent = leaf.derive_operation("Kind", operation);
            auto child = add_child(parent);
            if (!child) {
                detail::model_put(output, "error", child.error().code());
                return output;
            }
            leaf = std::move(child).value();
        }
        scopes.emplace_back(leaf);
        scopes.emplace_back(root);
    } else {
        auto left_operation = root.derive_operation("Kind", operation);
        auto right_operation =
            shape == "operations" ? root.derive_operation("Kind", operation) : left_operation;
        auto left = add_child(left_operation);
        auto right = add_child(right_operation);
        if (!left || !right) {
            detail::model_put(output, "error", "REQUEST_COMMENT_REQUIRED");
            return output;
        }
        scopes.emplace_back(left.value());
        scopes.emplace_back(right.value());
        scopes.emplace_back(root);
        scopes.emplace_back(left.value());
        leaf = right.value();
    }
    auto nodes = QueryRequestTraceNode::from_scopes(memory, scopes);
    detail::model_put(output, "operation_comment", operation.comment());
    detail::model_put(output, "operation_debug", debug_string(memory, operation));
    detail::model_put(output, "root_debug", debug_string(memory, root));
    detail::model_put(output, "leaf_debug", debug_string(memory, leaf));
    detail::model_put(output, "tree", QueryRequestTraceNode::to_json_value(memory, nodes));
    QueryRequestScope copy(std::allocator_arg, Allocator(memory), leaf);
    detail::model_put(output, "same_copy", copy == leaf);
    detail::model_put(output, "root_matches", leaf.root_request() == root);
    Json::Array chain(memory);
    for (const auto& node : leaf.trace_chain()) {
        auto item = detail::model_json(memory);
        detail::model_put(item, "kind", debug_string(memory, node.kind));
        detail::model_put(item, "name", node.entity_type);
        detail::model_put(item, "detail", node.comment);
        chain.emplace_back(std::move(item));
    }
    detail::model_put(output, "chain", chain);
    SelectQuery selected(std::allocator_arg, Allocator(memory), "School");
    selected.with_request_scope(leaf);
    auto selected_copy = selected.clone(memory);
    selected_copy.clear_request_scope();
    detail::model_put(
        output, "copy_scope_cleared", selected.request_scope() && !selected_copy.request_scope());
    detail::model_put(output, "bound_comment", *selected.comment_text);
    detail::model_put(output, "bound_purpose", *selected.purpose_text);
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
                throw std::invalid_argument("Invalid request-tree input");
            }
            std::cout << observe(memory, *input).dump(memory) << '\n';
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
