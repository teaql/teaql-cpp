#include "../../measurements/migration/2026_11_23_rust_8_2_0/m6_debug_trace_examples.hpp"
#include <iostream>

namespace {
using namespace teaql;
namespace domain = cpp_native_metadata;
namespace help = domain::assist_runtime;
using Evidence = help::SafeSqlEvidence;

template <class T>
concept HasRawBindings = requires(const T& value) { value.params; };

template <class T>
concept HasRenderedSql = requires(const T& value) { value.debug_sql; };

static_assert(!HasRawBindings<Evidence> && !HasRenderedSql<Evidence>);

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void owned_chain(const TraceChain& chain, Memory destination) {
    check(chain.get_allocator().resource() == destination,
          "Each copied chain uses its explicit destination allocator");
    for (const auto& node : chain) {
        check(node.entity_type.get_allocator().resource() == destination &&
                  node.comment.get_allocator().resource() == destination,
              "Every nested trace-node string uses the destination allocator");
    }
}

void owned_evidence(const Evidence& evidence, Memory destination) {
    check(evidence.parameterized_sql.get_allocator().resource() == destination &&
              evidence.result_summary.get_allocator().resource() == destination,
          "SQL and summary strings use the same explicit destination");
    owned_chain(evidence.trace_chain, destination);
    owned_chain(evidence.trace_path, destination);
}

bool same(const Evidence& left, const Evidence& right) {
    return left.operation == right.operation && left.parameterized_sql == right.parameterized_sql &&
           left.parameter_count == right.parameter_count && left.elapsed == right.elapsed &&
           left.result_count == right.result_count && left.affected_rows == right.affected_rows &&
           left.result_summary == right.result_summary && left.trace_chain == right.trace_chain &&
           left.trace_path == right.trace_path;
}

void empty_chains(UserContext& user_context) {
    auto& entry = user_context.make<SqlLogEntry>(SqlLogOperation::Recover);
    auto& evidence = user_context.make<Evidence>(entry);
    owned_evidence(evidence, user_context.memory_resource());
    check(evidence.operation == "recover" && evidence.trace_chain.empty() &&
              evidence.trace_path.empty(),
          "Empty business and physical chains remain empty without fabricated nodes");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext global;
        auto next_user_context = global.make_user_context();
        auto user_context = global.make_user_context();
        domain::setup(*user_context);
        empty_chains(*user_context);
        help::enableAllSqlEvidence(*user_context);
        check(help::sqlEvidence(*user_context).empty(),
              "The complete emitted helper preserves an empty log collection");

        Ref<Evidence> source_reference, rebound_global, user_copy, user_moved;
        Evidence* retained_global = nullptr;
        {
            constexpr std::string_view binding = "PRIVATE_BINDING_CANARY_8_2_0";
            auto Q = user_context->queries<domain::query_factory>();
            const auto& rows = domain::require_value(
                Q.schools()
                    .withNameIs(binding)
                    .comment("Load a School using a parameterized business predicate")
                    .purpose("Verify complete business and physical Debug evidence")
                    .executeForList(*user_context)
                    .wait());
            check(rows.len() == 0, "The controlled binding selects no fixture rows");
            const auto& logs = user_context->sql_logs();
            const auto& evidence = help::sqlEvidence(*user_context);
            check(logs.size() == 1 && evidence.size() == logs.size(),
                  "The real SQLite query produces one complete evidence record");
            const auto& entry = logs.front();
            const auto& copied = evidence.front();
            check(copied.operation == help::sqlOperationName(entry.operation) &&
                      copied.parameterized_sql == entry.sql &&
                      copied.parameter_count == entry.parameter_count() &&
                      copied.elapsed == entry.elapsed &&
                      copied.result_count == entry.result_count &&
                      copied.affected_rows == entry.affected_rows &&
                      copied.result_summary == entry.result_summary,
                  "Existing SQL evidence fields remain complete and exact");
            check(!entry.trace_chain.empty() && !entry.trace_path.empty() &&
                      copied.trace_chain == entry.trace_chain &&
                      copied.trace_path == entry.trace_path,
                  "Both complete native trace chains are copied without reconstruction");
            check(copied.parameter_count > 0 &&
                      copied.parameterized_sql.find(binding) == String::npos,
                  "Safe evidence contains parameterized SQL rather than the binding value");
            for (const auto* chain : {&copied.trace_chain, &copied.trace_path}) {
                for (const auto& node : *chain) {
                    check(node.comment.find(binding) == String::npos &&
                              node.entity_type.find(binding) == String::npos,
                          "Copied trace metadata does not append raw binding values");
                }
            }
            owned_evidence(copied, user_context->memory_resource());

            source_reference = user_context->make_ref<Evidence>(copied);
            auto global_reference = user_context->make_global<Evidence>(copied);
            rebound_global = next_user_context->rebind_global(global_reference);
            user_copy = next_user_context->make_ref<Evidence>(copied);
            auto& movable = user_context->make<Evidence>(copied);
            user_moved = next_user_context->make_ref<Evidence>(std::move(movable));
            retained_global = &next_user_context->get(rebound_global);
            owned_evidence(*retained_global, global.memory_resource());
            owned_evidence(next_user_context->get(user_copy), next_user_context->memory_resource());
            owned_evidence(next_user_context->get(user_moved),
                           next_user_context->memory_resource());
            check(same(copied, *retained_global) &&
                      same(copied, next_user_context->get(user_copy)) &&
                      same(copied, next_user_context->get(user_moved)),
                  "Copy and allocator-aware move preserve every node and existing evidence field");
            user_context->clear_sql_logs();
            check(user_context->sql_logs().empty() && same(copied, *retained_global),
                  "Clearing original logs does not alter an already copied complete record");
        }
        user_context->close();
        bool closed = false;
        try {
            (void)user_context->get(source_reference);
        } catch (const ReferenceError& error) {
            closed = error.kind() == ReferenceError::Kind::Closed;
        }
        check(closed, "The original checked reference fails after its Context closes");
        user_context.reset();
        check(same(*retained_global, next_user_context->get(user_copy)) &&
                  same(*retained_global, next_user_context->get(user_moved)),
              "Explicit Global and second-UserContext copies survive actual source destruction");
        owned_evidence(*retained_global, global.memory_resource());
        owned_evidence(next_user_context->get(user_copy), next_user_context->memory_resource());
        next_user_context->close();
        bool destination_closed = false;
        try {
            (void)next_user_context->get(user_copy);
        } catch (const ReferenceError& error) {
            destination_closed = error.kind() == ReferenceError::Kind::Closed;
        }
        check(destination_closed && global.live_user_bytes() == 0,
              "Destination borrows expire and all User arena blocks are returned");
        next_user_context.reset();
        owned_evidence(*retained_global, global.memory_resource());
        check(!retained_global->trace_chain.empty() && !retained_global->trace_path.empty(),
              "Explicit Global ownership preserves both chains after both UserContexts close");
        std::cout << "Generated Debug trace evidence 8.2.0 passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
