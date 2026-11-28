#include <teaql/core/detail/model_json.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/log_formatter.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include "fixture_value.hpp"
#include <filesystem>
#include <iostream>

namespace {
TraceKind trace_kind(const Json& value) {
    constexpr std::string_view names[]{"Operation",
                                       "Request",
                                       "Relation",
                                       "Entity",
                                       "Provider",
                                       "Sql",
                                       "Comment",
                                       "Purpose",
                                       "AuditReason"};
    for (std::size_t index = 0; index < std::size(names); ++index) {
        if (text(value) == names[index]) {
            return static_cast<TraceKind>(index);
        }
    }
    throw std::invalid_argument("Unknown canonical trace kind");
}

template <class T>
std::optional<T> optional_number(const Json& value) {
    if (std::holds_alternative<std::monostate>(value.data)) {
        return {};
    }
    return number<T>(value);
}

std::optional<String> optional_string(Memory memory, const Json& value) {
    if (std::holds_alternative<std::monostate>(value.data)) {
        return {};
    }
    return String(text(value), memory);
}

TraceChain traces(Memory memory, const Json& value) {
    TraceChain result(memory);
    for (const auto& node : std::get<Json::Array>(value.data)) {
        result.emplace_back(trace_kind(field(node, "kind")),
                            text(field(node, "entity")),
                            text(field(node, "detail")),
                            optional_number<std::uint64_t>(field(node, "id")));
    }
    return result;
}

Json evaluate(Memory memory, const Json& test_case) {
    const auto& input = field(test_case, "input");
    auto caller = traces(memory, field(input, "caller_trace"));
    SqlLogEntry entry(std::allocator_arg, Allocator(memory));
    constexpr std::string_view operations[]{"Select", "Insert", "Update", "Delete", "Recover"};
    for (std::size_t index = 0; index < std::size(operations); ++index) {
        if (text(field(input, "operation")) == operations[index]) {
            entry.operation = static_cast<SqlLogOperation>(index);
        }
    }
    const auto& outcome = field(input, "outcome");
    if (auto value = std::get_if<String>(&outcome.data)) {
        if (*value == "success") {
            entry.log_context.execution_outcome = SqlExecutionOutcome::Success;
        } else if (*value == "failure") {
            entry.log_context.execution_outcome = SqlExecutionOutcome::Failure;
        } else if (*value == "cancelled") {
            entry.log_context.execution_outcome = SqlExecutionOutcome::Cancelled;
        }
    }
    entry.log_context.request_trace_chain.emplace_back(
        TraceKind::Comment, "ignored_context", "CONTEXT_TRACE_MUST_NOT_RENDER");
    const auto& tree = field(input, "request_tree");
    if (const auto* nodes = std::get_if<Json::Array>(&tree.data)) {
        entry.log_context.request_tree.emplace(memory);
        for (const auto& node : *nodes) {
            const auto method = optional_string(memory, field(node, "method"));
            entry.log_context.request_tree->emplace_back(
                number<std::size_t>(field(node, "id")),
                optional_number<std::size_t>(field(node, "parent")),
                trace_kind(field(node, "kind")),
                text(field(node, "name")),
                text(field(node, "detail")),
                method ? std::optional<std::string_view>(*method) : std::nullopt);
        }
    }
    entry.comment = optional_string(memory, field(input, "comment"));
    entry.purpose = optional_string(memory, field(input, "purpose"));
    entry.audit_reason = optional_string(memory, field(input, "audit_reason"));
    entry.trace_path.emplace_back(TraceKind::Provider, "ignored_path", "PATH_MUST_NOT_RENDER");
    entry.trace_chain = traces(memory, field(input, "business_trace"));
    entry.sql = "RAW_SQL_MUST_NOT_RENDER";
    entry.debug_sql = text(field(input, "safe_sql"));
    entry.result_summary = text(field(input, "summary"));
    const auto& duration = std::get<Json::Array>(field(input, "elapsed").data);
    entry.elapsed =
        LogDuration(number<std::uint64_t>(duration[0]), number<std::uint32_t>(duration[1]));
    SqlLogEntry snapshot(std::allocator_arg, Allocator(memory), entry);
    TraceChain caller_snapshot(caller, memory);
    const auto formatted = HumanReaderFormatter{}.format_sql_log(memory, caller, entry);
    auto result = detail::model_json(memory);
    detail::model_put(result, "name", text(field(test_case, "name")));
    detail::model_put(result, "text", formatted);
    detail::model_put(result, "source_intact", entry == snapshot && caller == caller_snapshot);
    return result;
}
}

int main() {
    constexpr std::string_view bootstrap = "formatter_bootstrap.log";
    if (std::filesystem::exists(bootstrap)) {
        throw std::invalid_argument("The formatter fixture requires an empty owned directory");
    }
    {
        GlobalContext global;
        auto memory = global.memory_resource();
        RuntimeLoggingOptions options(std::allocator_arg, Allocator(memory));
        options.environment.emplace(memory);
        options.environment->emplace(String("TEAQL_LOG_ENDPOINT", memory),
                                     String(bootstrap, memory));
        auto& logger = global.make_resource<RuntimeLogger>(options);
        std::string line;
        while (std::getline(std::cin, line)) {
            auto user_context = global.make_user_context(logger);
            auto user_memory = user_context->memory_resource();
            auto input = Json::parse(user_memory, line);
            if (!input) {
                throw std::invalid_argument("Invalid formatter fixture JSON");
            }
            std::cout << evaluate(user_memory, *input).dump(user_memory) << '\n';
        }
    }
    if (!std::filesystem::remove(bootstrap)) {
        throw std::runtime_error("Cannot remove the owned formatter bootstrap log");
    }
}
