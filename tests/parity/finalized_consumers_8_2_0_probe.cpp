#include "indexed_mutation_values_observer_std.hpp"
#ifdef TEAQL_FINALIZED_CONSUMERS_MODULE
import teaql_runtime;
#else
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/mutation_policy_debug.hpp>
#include <teaql/runtime/graph_debug.hpp>
#include <teaql/runtime/checker_model_debug.hpp>
#endif
#include "finalized_consumers_fixture.hpp"

namespace {
using namespace teaql;
namespace f = finalized_consumers_fixture;

const Json& field(const Json& input, std::string_view name) {
    return std::get<Json::Object>(input.data).find(name)->second;
}

std::string_view text(const Json& input) {
    return std::get<String>(input.data);
}

template <class T>
void put(Json& output, std::string_view name, T&& value) {
    auto memory = output.memory_resource();
    std::get<Json::Object>(output.data)
        .emplace(String(name, memory), Json(memory, std::forward<T>(value)));
}

Json evaluate(UserContext& user_context, const Json& input) {
    auto memory = user_context.memory_resource();
    auto values = std::get<bool>(field(input, "indexed").data)
                      ? EntityValues::indexed(memory, *f::Item::symbols())
                      : f::input(memory);
    values.insert_named("id", Value(memory, std::uint64_t{1}));
    if (std::get<bool>(field(input, "present").data)) {
        const auto& name = field(input, "value");
        values.insert_named("display_name",
                            std::holds_alternative<std::monostate>(name.data)
                                ? Value(memory)
                                : Value(memory, text(name)));
    }
    Json output(memory, Json::Object(memory));
    put(output, "id", field(input, "id"));
    if (text(field(input, "kind")) == "plan") {
        auto operation = text(field(input, "operation"));
        auto kind = operation == "Create"   ? MutationOperationKind::Create
                    : operation == "Update" ? MutationOperationKind::Update
                    : operation == "Delete" ? MutationOperationKind::Delete
                                            : MutationOperationKind::Recover;
        MutationPlan plan(std::allocator_arg, Allocator(memory));
        plan.execution_id = "reviewed";
        plan.request_key = "Item.saveGraph";
        plan.root_entity_type = "Item";
        plan.audit_reason.emplace("Inspect finalized business fields", memory);
        auto key = EntityKey::for_type<f::Item>(memory, std::uint64_t{1});
        plan.operations.emplace_back(kind, key);
        plan.operations.back().original_version = operation == "Recover" ? -3 : 3;
        plan.operations.back().changed_values = values.into_mutation_values(memory);
        values.insert_named("display_name", Value(memory, "later"));
        put(output, "debug", debug_string(memory, plan));
        put(output, "pretty", debug_string(memory, plan, {.pretty = true}));
        put(output, "bound", plan.operations.back().changed_values.symbols() != nullptr);
        return output;
    }
    auto& logic = user_context.make_resource<f::Logic>(text(field(input, "action")));
    auto& adapter =
        user_context.make_resource<TypedEntityChecker<f::Item, f::Logic>>(user_context, logic);
    CheckResults results(memory);
    auto location = ObjectLocation::root(memory).member("items").element(2);
    std::optional<String> panic;
    try {
        const auto& effective = field(input, "effective");
        if (const auto* changed = std::get_if<bool>(&effective.data)) {
            adapter.check_and_fix_for_mutation(user_context, values, location, results, *changed);
        } else {
            adapter.check_and_fix(user_context, values, location, results);
        }
    } catch (const std::exception& error) {
        panic.emplace(error.what(), memory);
    }
    // Match the explicit public legacy-view operation in the Rust observer.
    (void)static_cast<const Record&>(std::as_const(values).fields);
    put(output, "debug", debug_string(memory, values));
    put(output, "pretty", debug_string(memory, values, {.pretty = true}));
    put(output, "bound", values.symbols() != nullptr);
    put(output, "panic", panic ? Json(memory, *panic) : Json(memory));
    put(output, "fixes", std::uint64_t(logic.fix_calls));
    put(output, "checks", std::uint64_t(logic.check_calls));
    put(output, "finalized", std::uint64_t(logic.finalized_calls));
    put(output, "finalized_bound", logic.finalized_bound);
    Json::Array findings(memory);
    for (const auto& result : results) {
        Json finding(memory, Json::Object(memory));
        put(finding, "rule", debug_string(memory, result.rule));
        put(finding, "path", result.location.model_path(memory));
        put(finding, "message", result.message ? Json(memory, *result.message) : Json(memory));
        findings.emplace_back(std::move(finding));
    }
    put(output, "results", std::move(findings));
    return output;
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    std::string line;
    while (std::getline(std::cin, line)) {
        auto user_context = global.make_user_context();
        auto memory = user_context->memory_resource();
        auto input = Json::parse(memory, line);
        if (!input) {
            return 2;
        }
        std::cout << evaluate(*user_context, input.value()).dump(memory) << '\n';
    }
}
