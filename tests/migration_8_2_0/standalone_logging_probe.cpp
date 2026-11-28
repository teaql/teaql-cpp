#include <teaql/runtime/context.hpp>
#include <teaql/runtime/log_manager.hpp>
#include <teaql/core/detail/debug.hpp>
#include <teaql/core/detail/model_json.hpp>
#include "../support/runtime_logging_fixture.hpp"
#include "../parity/fixture_value.hpp"
#include <cstdlib>
#include <filesystem>
#include <iostream>

namespace {
void environment(const Json& values) {
    for (const auto& [key, value] : std::get<Json::Object>(values.data)) {
        if (auto* string = std::get_if<String>(&value.data)) {
            if (setenv(key.c_str(), string->c_str(), 1) != 0) {
                throw std::runtime_error("Cannot set standalone observer environment");
            }
        } else if (unsetenv(key.c_str()) != 0) {
            throw std::runtime_error("Cannot clear standalone observer environment");
        }
    }
}

SqlLogEntry sql_entry(Memory memory, const Json& step) {
    SqlLogEntry entry(std::allocator_arg, Allocator(memory), SqlLogOperation::Update);
    entry.log_context.database_kind.emplace("sqlite", memory);
    entry.log_context.generated_sql = true;
    entry.log_context.parameter_policies = {SqlParameterLogPolicy::Masked,
                                            SqlParameterLogPolicy::Credential,
                                            SqlParameterLogPolicy::Plain};
    entry.log_context.execution_outcome = SqlExecutionOutcome::Success;
    if (auto* outcome = optional(step, "outcome")) {
        entry.log_context.execution_outcome.reset();
        if (auto* value = std::get_if<String>(&outcome->data)) {
            if (*value == "success") {
                entry.log_context.execution_outcome = SqlExecutionOutcome::Success;
            } else if (*value == "failure") {
                entry.log_context.execution_outcome = SqlExecutionOutcome::Failure;
            } else if (*value == "cancelled") {
                entry.log_context.execution_outcome = SqlExecutionOutcome::Cancelled;
            }
        }
    }
    entry.comment.emplace("change PRIVATE-BUSINESS PASSWORD-CANARY 7", memory);
    entry.purpose.emplace("verify standalone privacy", memory);
    entry.trace_path.emplace_back(TraceKind::Sql, "sqlite", "physical path");
    entry.trace_chain.emplace_back(TraceKind::Request, "Order", "business path");
    entry.sql = "UPDATE orders SET name = ?, password = ? WHERE id = ?";
    entry.params.emplace_back(Value(memory, "PRIVATE-BUSINESS"));
    entry.params.emplace_back(Value(memory, "PASSWORD-CANARY"));
    entry.params.emplace_back(Value(memory, std::uint64_t(7)));
    entry.log_context.intent_redactions.capture_target_id(entry.params[2]);
    entry.debug_sql = "UNTRUSTED PRIVATE-BUSINESS PASSWORD-CANARY";
    entry.pretty_sql = entry.debug_sql;
    entry.elapsed = {0, 1500};
    entry.affected_rows = 1;
    entry.result_summary = "1 rows affected";
    if (auto* invalid = optional(step, "invalid"); invalid && std::get<bool>(invalid->data)) {
        entry.sql = "SELECT ?4";
    }
    return entry;
}
}

int main() {
    try {
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
        GlobalContext global;
        test::RuntimeLoggingFixture fixture(global);
        auto user_context = fixture.make_user_context();
        auto memory = user_context->memory_resource();
        std::string input_line;
        std::getline(std::cin, input_line);
        auto input = Json::parse(memory, input_line);
        if (!input) {
            throw std::invalid_argument("An admitted standalone observer input is required");
        }
        environment(field(*input, "env"));
        auto& manager = global.log_manager();
        Json::Array steps(memory);
        bool intact = true;
        for (const auto& step : std::get<Json::Array>(field(*input, "steps").data)) {
            if (auto* delta = optional(step, "env")) {
                environment(*delta);
            }
            auto operation = text(field(step, "op"));
            bool ok = true;
            try {
                if (operation == "config") {
                    (void)manager.config();
                } else if (operation == "block") {
                    const std::filesystem::path path(text(field(step, "path")));
                    if (!std::filesystem::remove(path) ||
                        !std::filesystem::create_directory(path)) {
                        throw std::runtime_error("Cannot block the owned standalone destination");
                    }
                } else if (operation == "sql") {
                    auto entry = sql_entry(memory, step);
                    const auto before = detail::debug_sql_log(memory, entry);
                    manager.write_sql_log(memory, entry.trace_path, entry);
                    intact = intact && before == detail::debug_sql_log(memory, entry);
                } else if (operation == "audit") {
                    Record values(memory);
                    values.emplace("id", Value(memory, std::uint64_t(7)));
                    values.emplace("name", Value(memory, "PRIVATE-AUDIT"));
                    values.emplace("password", Value(memory, "PASSWORD-CANARY"));
                    auto event = RawAuditEvent::created(memory, "Order", values);
                    event.trace_chain.emplace_back(TraceKind::AuditReason,
                                                   "Order",
                                                   "change PRIVATE-AUDIT PASSWORD-CANARY 7",
                                                   7);
                    const auto before = detail::debug_audit_event(memory, event);
                    manager.write_audit_log(memory, event);
                    intact = intact && before == detail::debug_audit_event(memory, event);
                } else {
                    throw std::invalid_argument("Unknown admitted standalone operation");
                }
            } catch (const RuntimeLoggingError&) {
                ok = false;
            }
            auto result = detail::model_json(memory);
            detail::model_put(result, "op", operation);
            detail::model_put(result, "ok", ok);
            steps.emplace_back(std::move(result));
        }
        auto result = detail::model_json(memory);
        detail::model_put(result, "steps", std::move(steps));
        detail::model_put(result, "source_intact", intact);
        std::cout << "TEAQL_PROBE_RESULT " << result.dump(memory) << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
