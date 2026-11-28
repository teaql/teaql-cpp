#include "../support/joined_inheritance_8_2_0_fixture.hpp"
#include <teaql/core/detail/model_json.hpp>
#include <teaql/core/detail/debug.hpp>
#include <filesystem>
#include <iostream>

using namespace joined_inheritance;

namespace {
constexpr std::string_view write_reason =
    "Persist root_private / child_private / credential_private";
using Error = SqlExecutorError<MutationExecutorError>;

template <class T>
Json optional_json(Memory memory, const std::optional<T>& value) {
    return value ? Json(memory, *value) : Json(memory);
}

Json values_json(Memory memory, const Record& fields) {
    auto result = detail::model_json(memory);
    for (const auto& [name, value] : fields) {
        detail::model_put(result, name, detail::debug_value(memory, value));
    }
    return result;
}

Json rows_json(Memory memory, std::span<const CompactRow> rows) {
    Json::Array result(memory);
    for (const auto& row : rows) {
        auto fields = detail::model_json(memory);
        for (const auto& [name, value] : row.iter()) {
            detail::model_put(fields, name, detail::debug_value(memory, value));
        }
        result.emplace_back(std::move(fields));
    }
    return Json(memory, std::move(result));
}

Json metadata_json(Memory memory, const ExecutionMetadata& metadata) {
    constexpr std::string_view operations[]{
        "Query", "Insert", "Update", "Delete", "Recover", "Batch", "Schema"};
    constexpr std::string_view policies[]{"Unknown", "Plain", "Masked", "Credential"};
    constexpr std::string_view kinds[]{"Operation",
                                       "Request",
                                       "Relation",
                                       "Entity",
                                       "Provider",
                                       "Sql",
                                       "Comment",
                                       "Purpose",
                                       "AuditReason"};
    auto result = detail::model_json(memory);
    detail::model_put(result, "operation", operations[static_cast<unsigned>(metadata.operation)]);
    detail::model_put(result, "sql", optional_json(memory, metadata.parameterized_query));
    detail::model_put(result, "comment", optional_json(memory, metadata.comment));
    detail::model_put(result, "affected", optional_json(memory, metadata.affected_rows));
    detail::model_put(result, "count", optional_json(memory, metadata.result_count));
    detail::model_put(result,
                      "outcome",
                      metadata.sql_log.execution_outcome
                          ? Json(memory, as_str(*metadata.sql_log.execution_outcome))
                          : Json(memory));
    Json::Array params(memory), classifications(memory), trace(memory), statements(memory),
        secrets(memory), forced(memory);
    for (const auto& value : metadata.params) {
        params.emplace_back(detail::debug_value(memory, value));
    }
    for (const auto value : metadata.sql_log.parameter_policies) {
        classifications.emplace_back(policies[static_cast<unsigned>(value)]);
    }
    for (const auto& node : metadata.trace_chain) {
        auto value = detail::model_json(memory);
        detail::model_put(value, "kind", kinds[static_cast<unsigned>(node.kind)]);
        detail::model_put(value, "entity", node.entity_type);
        detail::model_put(value, "id", optional_json(memory, node.entity_id));
        detail::model_put(value, "comment", node.comment);
        trace.emplace_back(std::move(value));
    }
    for (const auto& value : metadata.statements) {
        statements.emplace_back(metadata_json(memory, value));
    }
    Vector<String> classified(memory), forced_values(memory);
    metadata.sql_log.intent_redactions.extend_secrets(false, classified);
    metadata.sql_log.intent_redactions.extend_secrets(true, forced_values);
    for (const auto& value : classified) {
        secrets.emplace_back(value);
    }
    for (const auto& value : forced_values) {
        forced.emplace_back(value);
    }
    detail::model_put(result, "params", std::move(params));
    detail::model_put(result, "policies", std::move(classifications));
    detail::model_put(result, "trace", std::move(trace));
    detail::model_put(result, "statements", std::move(statements));
    detail::model_put(result, "secrets", std::move(secrets));
    detail::model_put(result, "forced_secrets", std::move(forced));
    return result;
}

Json result_json(Memory memory, const Result<MutationResult, Error>& result) {
    auto output = detail::model_json(memory);
    if (!result) {
        detail::model_put(output, "error", result.error().to_string(memory));
    } else {
        detail::model_put(output, "affected", result.value().affected_rows);
        detail::model_put(
            output, "generated", values_json(memory, result.value().generated_values.fields));
        detail::model_put(output,
                          "snapshot",
                          result.value().persisted_snapshot
                              ? values_json(memory, result.value().persisted_snapshot->fields)
                              : Json(memory));
        detail::model_put(output, "metadata", metadata_json(memory, result.value().metadata));
    }
    return output;
}

Json snapshot(Fixture& fixture) {
    auto output = detail::model_json(fixture.memory);
    for (const auto& entity : fixture.models.values) {
        String sql("SELECT * FROM ", fixture.memory);
        sql.append(fixture.dialect.quote_ident(fixture.memory, entity.table_name))
            .append(" ORDER BY ")
            .append(fixture.dialect.quote_ident(fixture.memory,
                                                entity.require_id_property().column_name));
        auto rows = fixture.provider.fetch_all_compact(fixture.memory, fixture.raw(sql));
        if (!rows) {
            throw std::runtime_error("Cannot snapshot joined mutation storage");
        }
        detail::model_put(output, entity.name, rows_json(fixture.memory, rows.value()));
    }
    return output;
}

MutationRequest request(Fixture& fixture, const Json& config) {
    const auto memory = fixture.memory;
    const auto form = option(config, "form", "");
    const auto& leaf = fixture.leaf();
    const auto id = form == "missing_row" ? std::int64_t{999}
                                          : static_cast<std::int64_t>(fixture.models.values.size());
    const auto wrap = [&](auto&& command) {
        return MutationRequest(std::allocator_arg,
                               Allocator(memory),
                               std::forward<decltype(command)>(command),
                               write_reason);
    };
    if (form == "insert" || form == "duplicate_insert" || form == "rollback_insert") {
        InsertCommand insert(std::allocator_arg, Allocator(memory), leaf.name);
        insert.value("id", id)
            .value("version", 1)
            .value("name", "root_private")
            .value("password", "credential_private")
            .value("fee", Decimal::parse("3.50").value());
        for (std::size_t index = 1; index < fixture.models.values.size(); ++index) {
            insert.value(own_field(memory, index), "child_private");
        }
        return wrap(std::move(insert));
    }
    if (form.starts_with("recover") || form == "guard_recover") {
        RecoverCommand recover(std::allocator_arg, Allocator(memory), leaf.name, id, -1);
        if (form == "recover_id") {
            recover.value("id", 17);
        } else if (form == "recover_version") {
            recover.value("version", 17);
        } else if (form == "recover_unknown") {
            recover.value("missing", "child_private");
        } else {
            recover.value("name", "root_private")
                .value(own_field(memory, fixture.models.values.size() - 1), "child_private")
                .value("password", "credential_private");
        }
        return wrap(std::move(recover));
    }
    if (form == "delete_soft" || form == "delete_hard" || form == "stale_delete" ||
        form == "guard_hard_deny" || form == "guard_hard_allow") {
        DeleteCommand deletion(std::allocator_arg, Allocator(memory), leaf.name, id);
        deletion.expected_version(form == "stale_delete" ? 99 : 1);
        if (form != "delete_soft") {
            deletion.hard_delete();
        }
        return wrap(std::move(deletion));
    }
    UpdateCommand update(std::allocator_arg, Allocator(memory), leaf.name, id);
    if (form != "missing_version") {
        update.expected_version(form == "stale_update" ? 99 : 1);
    }
    if (form == "update_root") {
        update.value("name", "root_private");
    } else if (form == "update_middle") {
        update.value(own_field(memory, 1), "child_private");
    } else if (form == "update_leaf") {
        update.value(own_field(memory, fixture.models.values.size() - 1), "child_private");
    } else if (form == "guard_changed") {
        update.value("campus", "SOUTH");
    } else {
        update.value("name", "root_private")
            .value("password", "credential_private")
            .value("fee", Decimal::parse("10.25").value());
        for (std::size_t index = 1; index < fixture.models.values.size(); ++index) {
            update.value(own_field(memory, index), "child_private");
        }
    }
    if (form == "unowned_batch") {
        MutationRequest::Batch batch(memory);
        InsertCommand first(std::allocator_arg, Allocator(memory), "School");
        first.value("id", 999).value("version", 1).value("name", "first sibling");
        batch.emplace_back(std::move(first), "Write ordinary first sibling");
        batch.emplace_back(wrap(std::move(update)));
        return wrap(std::move(batch));
    }
    return wrap(std::move(update));
}

std::optional<Expr> guard(Fixture& fixture, const Json& config) {
    const auto form = option(config, "form", "");
    if (form == "guard_deny" || form == "guard_hard_deny") {
        return Expr::eq(fixture.memory, "campus", "forbidden");
    }
    if (form == "guard_changed" || form == "guard_hard_allow") {
        return Expr::eq(fixture.memory, "campus", "value");
    }
    if (form == "guard_allow" || form == "guard_recover" || form == "unowned_guard") {
        return Expr::eq(
            fixture.memory, "id", static_cast<std::int64_t>(fixture.models.values.size()));
    }
    return {};
}

struct Events {
    using allocator_type = Allocator;
    Vector<ExecutionMetadata> values;

    Events(std::allocator_arg_t, Allocator a) : values(a.resource()) {}
};

Json observe(Fixture& fixture, const Json& config) {
    const auto memory = fixture.memory;
    const auto form = option(config, "form", "");
    if (!fixture.user_context->ensure_schema().wait()) {
        throw std::runtime_error("Cannot prepare joined mutation schema");
    }
    if (form != "insert" && form != "rollback_insert") {
        fixture.seed();
    }
    const auto& root = fixture.models.values.front();
    if (form.starts_with("recover") || form == "guard_recover") {
        String sql("UPDATE ", memory);
        sql.append(fixture.dialect.quote_ident(memory, root.table_name))
            .append(" SET ")
            .append(
                fixture.dialect.quote_ident(memory, root.require_version_property().column_name))
            .append("=-1 WHERE ")
            .append(fixture.dialect.quote_ident(memory, root.require_id_property().column_name))
            .append("=")
            .append(std::to_string(fixture.models.values.size()));
        fixture.execute(sql);
    }
    if (form == "missing_child") {
        String sql("DELETE FROM ", memory);
        sql.append(fixture.dialect.quote_ident(memory, fixture.leaf().table_name))
            .append(" WHERE ")
            .append(fixture.dialect.quote_ident(memory,
                                                fixture.leaf().require_id_property().column_name))
            .append("=")
            .append(std::to_string(fixture.models.values.size()));
        fixture.execute(sql);
    }
    auto output = detail::model_json(memory);
    detail::model_put(output, "before", snapshot(fixture));
    Json::Array attempts(memory);
    for (unsigned attempt = 0; attempt < (form == "retry_update" ? 2u : 1u); ++attempt) {
        auto& events = fixture.user_context->make<Events>();
        ExecutionObserver observer(
            std::allocator_arg, Allocator(memory), [&events](const ExecutionMetadata& metadata) {
                events.values.emplace_back(metadata);
            });
        auto mutation = request(fixture, config);
        auto condition = guard(fixture, config);
        bool committed = false;
        const Result<MutationResult, Error>* result = nullptr;
        if (form.starts_with("unowned")) {
            result =
                condition
                    ? &fixture.service
                           .mutate_guarded_observed(memory,
                                                    GuardedMutationRequest(std::allocator_arg,
                                                                           Allocator(memory),
                                                                           std::move(mutation),
                                                                           std::move(*condition)),
                                                    observer)
                           .wait()
                    : &fixture.service.mutate_observed(memory, std::move(mutation), observer)
                           .wait();
        } else {
            const auto& opened = fixture.service.begin(memory).wait();
            if (!opened) {
                throw std::runtime_error("Cannot open joined mutation transaction");
            }
            auto& transaction = opened.value().get();
            result =
                condition
                    ? &opened.value()
                           .get_as<GuardedMutationExecutor<Error>>()
                           .mutate_guarded_observed(memory,
                                                    GuardedMutationRequest(std::allocator_arg,
                                                                           Allocator(memory),
                                                                           std::move(mutation),
                                                                           std::move(*condition)),
                                                    observer)
                           .wait()
                    : &transaction.mutate_observed(memory, std::move(mutation), observer).wait();
            committed = result->is_ok() && form != "rollback_insert" &&
                        (form != "retry_update" || attempt != 0);
            const auto& finished =
                committed ? transaction.commit(memory).wait() : transaction.rollback(memory).wait();
            if (!finished) {
                throw std::runtime_error("Cannot finish joined mutation transaction");
            }
        }
        auto record = detail::model_json(memory);
        detail::model_put(record, "result", result_json(memory, *result));
        Json::Array observed(memory);
        for (const auto& event : events.values) {
            observed.emplace_back(metadata_json(memory, event));
        }
        detail::model_put(record, "events", std::move(observed));
        detail::model_put(record, "committed", committed);
        detail::model_put(record, "after", snapshot(fixture));
        attempts.emplace_back(std::move(record));
    }
    detail::model_put(output, "attempts", std::move(attempts));
    detail::model_put(
        output, "autocommit", sqlite3_get_autocommit(fixture.connection.native_handle()) != 0);
    return output;
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    constexpr std::string_view bootstrap = "inheritance_bootstrap.log";
    if (std::filesystem::exists(bootstrap)) {
        throw std::invalid_argument("The joined write observer requires an empty owned directory");
    }
    for (std::string line; std::getline(std::cin, line);) {
        GlobalContext global;
        const auto test_case = Json::parse(global.memory_resource(), line);
        if (!test_case) {
            throw std::invalid_argument("Invalid joined write observer input");
        }
        Fixture fixture(global, field(*test_case, "input"));
        auto result = detail::model_json(fixture.memory);
        detail::model_put(result, "name", text(field(*test_case, "name")));
        detail::model_put(result, "output", observe(fixture, field(*test_case, "input")));
        std::cout << result.dump(fixture.memory) << '\n';
    }
    if (std::filesystem::exists(bootstrap) && !std::filesystem::remove(bootstrap)) {
        throw std::runtime_error("Cannot remove joined write bootstrap log");
    }
}
