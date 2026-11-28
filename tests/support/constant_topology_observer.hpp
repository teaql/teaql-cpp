// Current topology observer; model behavior is provided by the generated library.
#pragma once
#include <teaql/provider_sqlite/runtime_assembly.hpp>
#include <cstdlib>
#include <fstream>
#include <teaql/core/query_debug.hpp>
#include <teaql/runtime/checker_model_debug.hpp>
#include <sqlite3.h>
#include <iostream>

using namespace teaql;

namespace {
const Json& field(const Json& value, std::string_view key) {
    const auto& object = std::get<Json::Object>(value.data);
    auto found = object.find(key);
    if (found == object.end()) {
        throw std::runtime_error("Missing topology fixture field");
    }
    return found->second;
}

std::string_view text(const Json& value) {
    return std::get<String>(value.data);
}

template <class Model, class BaseLogic>
struct ExtensionLogic : BaseLogic {
    using allocator_type = Allocator;
    String mode;
    Json::Array& hooks;

    ExtensionLogic(std::allocator_arg_t, Allocator a, std::string_view mode, Json::Array& hooks)
        : BaseLogic(std::allocator_arg, a), mode(mode, a.resource()), hooks(hooks) {}

    void record(Model& entity,
                CheckObjectStatus status,
                const ObjectLocation& location,
                CheckResults& results) const {
        auto r = hooks.get_allocator().resource();
        String before(entity.code(), r);
        if (mode == "fix") {
            String changed(before, entity.memory_resource());
            changed += "-fixed";
            entity.updateCode(changed);
        }
        if (mode == "deny") {
            auto resource = results.get_allocator().resource();
            ObjectLocation path(std::allocator_arg, Allocator(resource), location);
            results.push_back(CheckResult::required(resource, std::move(path).member("code")));
        }
        Json::Object entry(r);
        entry.emplace("kind", Json(r, "checker"));
        entry.emplace("model", Json(r, Model::ENTITY_NAME));
        entry.emplace("status", Json(r, debug_string(r, status)));
        entry.emplace("before", Json(r, before));
        entry.emplace("after", Json(r, entity.code()));
        hooks.emplace_back(entry);
    }
};

struct CategoryLogic : ExtensionLogic<domain::Category, domain::CategoryCheckerLogic> {
    using ExtensionLogic::ExtensionLogic;

    void checkAndFixCategory(const UserContext&,
                             domain::Category& entity,
                             CheckObjectStatus status,
                             const ObjectLocation& location,
                             CheckResults& results) const override {
        record(entity, status, location, results);
    }
};

struct StatusLogic : ExtensionLogic<domain::Status, domain::StatusCheckerLogic> {
    using ExtensionLogic::ExtensionLogic;

    void checkAndFixStatus(const UserContext&,
                           domain::Status& entity,
                           CheckObjectStatus status,
                           const ObjectLocation& location,
                           CheckResults& results) const override {
        record(entity, status, location, results);
    }
};

struct ExtensionBehavior final : EntityDataServiceBehavior {
    using allocator_type = Allocator;
    String mode;
    Json::Array& hooks;

    ExtensionBehavior(std::allocator_arg_t, Allocator a, std::string_view mode, Json::Array& hooks)
        : mode(mode, a.resource()), hooks(hooks) {}

    RuntimeHookResult
    before_select(Memory r, const UserContext&, SelectQuery& query) const override {
        auto destination = hooks.get_allocator().resource();
        Json::Object entry(destination);
        entry.emplace("kind", Json(destination, "select"));
        entry.emplace("query", Json(destination, debug_string(destination, query)));
        hooks.emplace_back(entry);
        if (mode == "deny") {
            return RuntimeHookResult::err(r, RuntimeError::event(r, "topology select denial"));
        }
        return RuntimeHookResult::ok(r, {});
    }
};

static Json table(Memory r, sqlite3* database, std::string_view name) {
    sqlite3_stmt* raw = nullptr;
    if (sqlite3_prepare_v2(database,
                           "SELECT count(*) FROM sqlite_master WHERE type='table' AND name=?1",
                           -1,
                           &raw,
                           nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> exists(raw, sqlite3_finalize);
    sqlite3_bind_text(raw, 1, name.data(), static_cast<int>(name.size()), SQLITE_TRANSIENT);
    if (sqlite3_step(raw) != SQLITE_ROW) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
    if (!sqlite3_column_int64(raw, 0)) {
        return Json(r);
    }
    exists.reset();
    String query("SELECT * FROM ", r);
    query += name;
    query += " ORDER BY 1";
    if (sqlite3_prepare_v2(database, query.c_str(), -1, &raw, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> statement(raw, sqlite3_finalize);
    Json::Array rows(r);
    int status;
    while ((status = sqlite3_step(raw)) == SQLITE_ROW) {
        Json::Object row(r);
        for (int index = 0; index < sqlite3_column_count(raw); ++index) {
            Json value(r);
            switch (sqlite3_column_type(raw, index)) {
            case SQLITE_NULL:
                break;
            case SQLITE_INTEGER:
                value = Json(r, static_cast<std::int64_t>(sqlite3_column_int64(raw, index)));
                break;
            case SQLITE_FLOAT:
                value = Json(r, sqlite3_column_double(raw, index));
                break;
            default:
                value = Json(
                    r,
                    std::string_view(reinterpret_cast<const char*>(sqlite3_column_text(raw, index)),
                                     static_cast<std::size_t>(sqlite3_column_bytes(raw, index))));
                break;
            }
            row.emplace(String(sqlite3_column_name(raw, index), r), std::move(value));
        }
        rows.emplace_back(row);
    }
    if (status != SQLITE_DONE) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
    return Json(r, rows);
}

static Json snapshot(Memory r, sqlite3* database) {
    Json::Object result(r);
    result.emplace("platform", table(r, database, "platform_data"));
    result.emplace("status", table(r, database, "status_data"));
    result.emplace("category", table(r, database, "category_data"));
    result.emplace("ids", table(r, database, "teaql_id_space"));
    return Json(r, result);
}

static void fixture_sql(sqlite3* database, const char* query) {
    if (sqlite3_exec(database, query, nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
}

template <class Expression>
static Json expression_read(Memory r, const Expression& expression) {
    auto result = expression.tryEval();
    Json::Object output(r);
    if (result.isErr()) {
        output.emplace("state", Json(r, "NotLoaded"));
        output.emplace("value", Json(r));
        output.emplace("wire", result.error().to_wire(r).to_json(r));
    } else {
        const auto& value = result.value();
        output.emplace("state", Json(r, value ? "Value" : "Null"));
        output.emplace("value", value ? Json(r, *value) : Json(r));
        output.emplace("wire", Json(r));
    }
    return Json(r, output);
}

template <class T>
static Json scalar(Memory r, const T& value) {
    if constexpr (requires { value.has_value(); }) {
        if (value) {
            return Json(r, *value);
        }
        return Json(r);
    } else {
        return Json(r, value);
    }
}

static Json observe(GlobalContext& global, const Json& fixture) {
    const auto& input = field(fixture, "input");
    const bool extensions = text(field(fixture, "family")) == "extensions";
    auto r = global.memory_resource();
    auto connection = global.make_resource_ref<SqliteConnection>();
    auto inspection_user_context = global.make_user_context();
    auto* database =
        inspection_user_context->get(inspection_user_context->rebind_global(connection))
            .native_handle();
    const auto inspection_bytes = global.live_user_bytes();
    auto& hooks = global.make<Json::Array>();
    auto create = [&](bool extensions) {
        auto owner = global.make_user_context();
        auto& user_context = *owner;
        auto mode = text(field(input, "module"));
        auto& module = mode == "plain"      ? domain::module(user_context)
                       : mode == "checker"  ? domain::moduleWithCheckers(user_context)
                       : mode == "behavior" ? domain::moduleWithBehaviors(user_context)
                                            : domain::moduleWithBehaviorsAndCheckers(user_context);
        if (extensions) {
            auto checker_mode = text(field(input, "checker"));
            if (checker_mode != "none" && text(field(input, "target")) == "category") {
                auto& logic = user_context.make<CategoryLogic>(checker_mode, hooks);
                auto& checker = user_context.make<domain::CategoryChecker>(logic);
                auto& adapter =
                    user_context
                        .make<TypedEntityChecker<domain::Category, domain::CategoryChecker>>(
                            user_context, checker);
                module.checker(user_context, adapter);
            } else if (checker_mode != "none") {
                auto& logic = user_context.make<StatusLogic>(checker_mode, hooks);
                auto& checker = user_context.make<domain::StatusChecker>(logic);
                auto& adapter =
                    user_context.make<TypedEntityChecker<domain::Status, domain::StatusChecker>>(
                        user_context, checker);
                module.checker(user_context, adapter);
            }
            auto behavior_mode = text(field(input, "behavior"));
            if (behavior_mode != "none") {
                auto& behavior = user_context.make<ExtensionBehavior>(behavior_mode, hooks);
                module.entity_with_behavior<domain::Status>(user_context, behavior);
            }
        }
        auto& schema_provider = user_context.make<domain::LocalSchemaProvider>();
        assemble_generated_sqlite_runtime<domain::DataServiceExecutor>(
            user_context, module, user_context.rebind_global(connection), schema_provider);
        user_context.set_trace_id("constant-topology");
        user_context.set_user_identifier("fixture");
        if (std::get<bool>(field(input, "logging").data)) {
            user_context.enable_all_sql_log();
        } else {
            user_context.disable_sql_log();
        }
        return owner;
    };
    auto state = text(field(input, "state"));
    Json warmup_error(r);
    if (state != "fresh") {
        auto user_context = create(false);
        const auto& result = user_context->ensure_schema().wait();
        if (!result) {
            warmup_error = Json(r, result.error().to_string(r));
        }
        user_context.reset();
        if (std::holds_alternative<std::monostate>(warmup_error.data)) {
            if (state == "drift") {
                fixture_sql(
                    database,
                    "UPDATE category_data SET code='STALE',version=3 WHERE id=(SELECT MIN(id) FROM category_data); UPDATE status_data SET code='STALE',version=3 WHERE id=(SELECT MIN(id) FROM status_data)");
            } else if (state == "missing") {
                fixture_sql(
                    database,
                    "DELETE FROM status_data WHERE id=12; DELETE FROM category_data WHERE id=22");
            } else if (state == "deleted") {
                fixture_sql(
                    database,
                    "UPDATE category_data SET version=-1 WHERE id=(SELECT MIN(id) FROM category_data); UPDATE status_data SET version=-1 WHERE id=11");
            } else if (state == "extra") {
#ifdef TEAQL_TOPOLOGY_SELF_PARENT
                fixture_sql(
                    database,
                    "INSERT INTO category_data(id,platform,parent,code,version) VALUES(999,1,1,'EXTRA_CATEGORY',4)");
#else
                fixture_sql(
                    database,
                    "INSERT INTO category_data(id,platform,code,version) VALUES(999,1,'EXTRA_CATEGORY',4)");
#endif
                fixture_sql(
                    database,
                    "INSERT INTO status_data(id,platform,category,code,version) VALUES(777,1,999,'EXTRA',4)");
            } else if (state != "existing") {
                throw std::runtime_error("Unknown constant topology state");
            }
        }
    }
    Json::Array rounds(r);
    for (std::uint64_t index = 0; index < std::get<std::uint64_t>(field(input, "rounds").data);
         ++index) {
        Json::Object round(r);
        round.emplace("before", snapshot(r, database));
        auto user_context = create(extensions);
        const auto& result = user_context->ensure_schema().wait();
        round.emplace("error", result ? Json(r) : Json(r, result.error().to_string(r)));
        auto root = user_context->require_active_root("Platform");
        round.emplace("root",
                      root ? Json(r, root.value().get().id) : Json(r, root.error().to_string(r)));
        auto Q = user_context->queries<domain::query_factory>();
        auto categories = Q.categories().selectSelfFields();
#ifdef TEAQL_TOPOLOGY_SELF_PARENT
        categories.selectParent();
#endif
        const auto& queried = Q.statuses()
                                  .selectSelfFields()
                                  .selectCategoryWith(categories)
                                  .orderByIdAsc()
                                  .comment("what: inspect constant topology rows")
                                  .purpose("why: verify generated identifier and seed behavior")
                                  .executeForList(*user_context)
                                  .wait();
        round.emplace("query_error", queried ? Json(r) : Json(r, queried.error().to_string(r)));
        Json::Array values(r);
        if (queried) {
            for (const auto& entity : queried.value().data) {
                Json::Object row(r);
                row.emplace("id", Json(r, entity.id()));
                row.emplace("version", Json(r, entity.version()));
                row.emplace("code", Json(r, entity.code()));
                row.emplace("category_id", scalar(r, entity.categoryId()));
                row.emplace("expression", expression_read(r, domain::E::status(entity).getCode()));
                row.emplace("category",
                            expression_read(r, domain::E::status(entity).getCategory().getCode()));
#ifdef TEAQL_TOPOLOGY_SELF_PARENT
                row.emplace("parent",
                            expression_read(
                                r, domain::E::status(entity).getCategory().getParent().getCode()));
#else
                Json::Object parent(r);
                parent.emplace("value", Json(r));
                parent.emplace("state", Json(r, "NotApplicable"));
                parent.emplace("wire", Json(r));
                row.emplace("parent", Json(r, parent));
#endif
                values.emplace_back(row);
            }
        }
        round.emplace("values", Json(r, values));
        round.emplace("after", snapshot(r, database));
        Json::Array logs(r);
        for (const auto& entry : user_context->sql_logs()) {
            Json::Object log(r);
            log.emplace("sql", Json(r, entry.sql));
            log.emplace("comment", entry.comment ? Json(r, *entry.comment) : Json(r));
            log.emplace("purpose", entry.purpose ? Json(r, *entry.purpose) : Json(r));
            log.emplace("audit_as", entry.audit_reason ? Json(r, *entry.audit_reason) : Json(r));
            Json::Array params(r);
            for (const auto& value : entry.params) {
                params.emplace_back(debug_string(r, value));
            }
            log.emplace("params", Json(r, params));
            logs.emplace_back(log);
        }
        round.emplace("logs", Json(r, logs));
        user_context.reset();
        round.emplace("after_close", snapshot(r, database));
        rounds.emplace_back(round);
    }
    Json::Object output(r);
    output.emplace("warmup_error", std::move(warmup_error));
    output.emplace("rounds", Json(r, rounds));
    output.emplace("hooks", Json(r, hooks));
    if (global.live_user_bytes() != inspection_bytes) {
        throw std::runtime_error("Topology Context memory remains after close");
    }
    return Json(r, output);
}
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext input_global;
        auto r = input_global.memory_resource();
        const auto* path = std::getenv("TEAQL_CONSTANT_TOPOLOGY_CASES");
        if (!path) {
            throw std::runtime_error("Require complete current topology inputs");
        }
        std::ifstream stream(path, std::ios::binary);
        String input(r);
        input.assign(std::istreambuf_iterator<char>(stream), {});
        auto corpus = Json::parse(r, input);
        if (!corpus || text(field(*corpus, "schema")) != "teaql.cpp.constant_topology_cases.v1") {
            throw std::runtime_error("Invalid current topology corpus");
        }
        std::cout << "{\"input\":" << Json(r, input).dump(r)
                  << ",\"kind\":" << Json(r, std::string_view(TEAQL_TOPOLOGY_KIND)).dump(r)
                  << ",\"cases\":[";
        bool first = true;
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
            if (text(field(fixture, "kind")) != TEAQL_TOPOLOGY_KIND) {
                continue;
            }
            if (!first) {
                std::cout << ',';
            }
            first = false;
            GlobalContext global;
            auto case_resource = global.memory_resource();
            auto value = observe(global, fixture);
            auto record = detail::model_json(case_resource);
            detail::model_put(record, "id", field(fixture, "id"));
            detail::model_put(record, "value", value);
            std::cout << record.dump(case_resource);
        }
        std::cout << "]}\n";
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
