#include <cpp_nullable_candidates_8_2_0.hpp>
#include <cstdlib>
#include <fstream>
#include <teaql/core/query_debug.hpp>
#include <iostream>
#include <sqlite3.h>

using namespace cpp_nullable_candidates_8_2_0;
using namespace teaql;

static const Json& field(const Json& input, std::string_view key) {
    const auto& fields = std::get<Json::Object>(input.data);
    auto found = fields.find(key);
    if (found == fields.end()) {
        throw std::runtime_error("Missing candidate fixture field");
    }
    return found->second;
}

static std::string_view text(const Json& input) {
    return std::get<String>(input.data);
}

static void put(Json::Object& out, Memory r, std::string_view key, Json value) {
    out.emplace(String(key, r), std::move(value));
}

template <class T>
static Json scalar(Memory r, const T& value) {
    if constexpr (requires {
                      value.has_value();
                      *value;
                  }) {
        return value ? scalar(r, *value) : Json(r);
    } else {
        return Json(r, value);
    }
}

template <class T>
static Json expression(Memory r, const RuntimeExpression<T>& value) {
    auto result = value.tryEval();
    Json::Object out(r);
    if (result.isOk()) {
        if (result.value()) {
            put(out, r, "state", Json(r, "Value"));
            put(out, r, "value", scalar(r, *result.value()));
        } else {
            put(out, r, "state", Json(r, "Null"));
        }
    } else {
        put(out, r, "state", Json(r, "NotLoaded"));
        put(out, r, "wire", result.error().to_wire(r).to_json(r));
        put(out, r, "human", Json(r, result.error().to_string(r)));
    }
    return Json(r, out);
}

template <class T>
static auto entity_expression_for(const T& entity) {
    if constexpr (std::same_as<T, Person>) {
        return E::person(entity);
    } else {
        return E::document(entity);
    }
}

template <class T>
static Json view(Memory r, const T& entity) {
    auto E = entity_expression_for(entity);
    Json::Array flags(r), expressions(r);
    for (bool value :
         {entity.statusIsDraft(), entity.statusIsInProgress(), entity.statusIsDone()}) {
        flags.emplace_back(value);
    }
    for (const auto& value : {E.statusIsDraft(), E.statusIsInProgress(), E.statusIsDone()}) {
        expressions.emplace_back(expression(r, value));
    }
    Json::Object out(r);
    put(out, r, "id", scalar(r, entity.statusId()));
    put(out, r, "idExpression", expression(r, E.getStatusId()));
    put(out, r, "loaded", Json(r, entity.is_loaded("status_id")));
    put(out, r, "flags", Json(r, flags));
    put(out, r, "expressions", Json(r, expressions));
    auto changed = entity.changedStatusId();
    put(out, r, "changed", changed ? changed->to_json_value(r) : Json(r));
    return Json(r, out);
}

template <class T>
static Json model(UserContext& user_context, const Json& input) {
    auto r = user_context.memory_resource();
    teaql::Record row(r);
    row.emplace(String("id", r), Value(r, std::uint64_t{7}));
    row.emplace(String("version", r), Value(r, std::int64_t{3}));
    row.emplace(String("name", r), Value(r, "original"));
    row.emplace(String("tenant_id", r), Value(r, std::uint64_t{1}));
    row.emplace(String("phase", r), Value(r, "Draft"));
    row.emplace(String("active", r), Value(r, true));
    if constexpr (std::same_as<T, Document>) {
        row.emplace(String("quantity", r), Value(r, std::int64_t{7}));
    }
    if (std::get<bool>(field(input, "loaded").data)) {
        const auto& id = field(input, "id");
        row.emplace(String("status_id", r),
                    std::holds_alternative<std::monostate>(id.data)
                        ? Value(r)
                        : Value(r, std::get<std::uint64_t>(id.data)));
    }
    auto decoded = T::from_compact_row(r, CompactRow(std::allocator_arg, Allocator(r), row));
    auto& entity = user_context.make<T>(require_value(decoded));
    entity.attachRuntimeStateRecursive(user_context.entity_runtime_state());
    auto& copy = user_context.make<T>(entity);
    auto before = view(r, entity);
    for (int index = 0; index < (std::get<bool>(field(input, "repeat").data) ? 2 : 1); ++index) {
        auto candidate = text(field(input, "candidate"));
        if (candidate == "draft") {
            entity.updateStatusToDraft();
        } else if (candidate == "in_progress") {
            entity.updateStatusToInProgress();
        } else if (candidate == "done") {
            entity.updateStatusToDone();
        }
    }
    Json::Object out(r);
    put(out, r, "before", std::move(before));
    put(out, r, "after", view(r, entity));
    put(out, r, "copy", view(r, copy));
    return Json(r, out);
}

template <class Request>
static void filter(Request& request, const Json& input) {
    auto name = text(field(input, "field"));
    auto candidate = text(field(input, "candidate"));
    bool negative = std::get<bool>(field(input, "negative").data);
    if (name == "status_nullability") {
        candidate == "unknown" ? request.haveNoStatus() : request.haveStatus();
        return;
    }
    if constexpr (requires { request.whoseStatusIsDraft(); }) {
        if (name == "status") {
            if (candidate == "draft") {
                negative ? request.whoseStatusIsNotDraft() : request.whoseStatusIsDraft();
            } else if (candidate == "in_progress") {
                negative ? request.whoseStatusIsNotInProgress() : request.whoseStatusIsInProgress();
            } else {
                negative ? request.whoseStatusIsNotDone() : request.whoseStatusIsDone();
            }
        } else {
            if (candidate == "draft") {
                negative ? request.whosePhaseIsNotDraft() : request.whosePhaseIsDraft();
            } else if (candidate == "in_progress") {
                negative ? request.whosePhaseIsNotInProgress() : request.whosePhaseIsInProgress();
            } else {
                negative ? request.whosePhaseIsNotDone() : request.whosePhaseIsDone();
            }
        }
    } else {
        if (name == "status") {
            if (candidate == "draft") {
                negative ? request.withStatusIsNotDraft() : request.withStatusIsDraft();
            } else if (candidate == "in_progress") {
                negative ? request.withStatusIsNotInProgress() : request.withStatusIsInProgress();
            } else {
                negative ? request.withStatusIsNotDone() : request.withStatusIsDone();
            }
        } else if (name == "tag") {
            if (candidate == "red") {
                negative ? request.withTagIsNotRed() : request.withTagIsRed();
            } else if (candidate == "blue") {
                negative ? request.withTagIsNotBlue() : request.withTagIsBlue();
            } else {
                negative ? request.withTagIsNotNull() : request.withTagIsNull();
            }
        } else if (name == "tag_nullability") {
            candidate == "unknown" ? request.withTagIsUnknown() : request.withTagIsKnown();
        } else {
            if (candidate == "draft") {
                negative ? request.withPhaseIsNotDraft() : request.withPhaseIsDraft();
            } else if (candidate == "in_progress") {
                negative ? request.withPhaseIsNotInProgress() : request.withPhaseIsInProgress();
            } else {
                negative ? request.withPhaseIsNotDone() : request.withPhaseIsDone();
            }
        }
    }
}

static void execute_fixture_sql(sqlite3* database, const char* statement) {
    if (sqlite3_exec(database, statement, nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(database));
    }
}

Json rows(Memory r, sqlite3* database) {
    auto output = detail::model_json(r);
    for (auto [name, table, order] : {std::tuple{"tenant", "tenant_data", "id"},
                                      std::tuple{"status", "order_status_data", "id"},
                                      std::tuple{"document", "document_data", "id"},
                                      std::tuple{"person", "person_data", "id"},
                                      std::tuple{"entry", "entry_data", "id"}}) {
        sqlite3_stmt* raw = nullptr;
        if (sqlite3_prepare_v2(
                database,
                "SELECT EXISTS(SELECT 1 FROM sqlite_master WHERE type='table' AND name=?)",
                -1,
                &raw,
                nullptr) != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> existence(raw, sqlite3_finalize);
        if (sqlite3_bind_text(existence.get(), 1, table, -1, SQLITE_STATIC) != SQLITE_OK ||
            sqlite3_step(existence.get()) != SQLITE_ROW) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        bool present = sqlite3_column_int64(existence.get(), 0) != 0;
        existence.reset();
        Json::Array values(r);
        if (present) {
            String sql("SELECT * FROM ", r);
            sql += table;
            sql += " ORDER BY ";
            sql += order;
            raw = nullptr;
            if (sqlite3_prepare_v2(database, sql.c_str(), -1, &raw, nullptr) != SQLITE_OK) {
                throw std::runtime_error(sqlite3_errmsg(database));
            }
            std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> statement(raw,
                                                                                 sqlite3_finalize);
            int status;
            while ((status = sqlite3_step(statement.get())) == SQLITE_ROW) {
                auto value = detail::model_json(r);
                for (int i = 0; i < sqlite3_column_count(statement.get()); ++i) {
                    Json cell(r);
                    switch (sqlite3_column_type(statement.get(), i)) {
                    case SQLITE_NULL:
                        break;
                    case SQLITE_INTEGER:
                        cell = Json(r, std::int64_t(sqlite3_column_int64(statement.get(), i)));
                        break;
                    case SQLITE_FLOAT:
                        cell = Json(r, sqlite3_column_double(statement.get(), i));
                        break;
                    case SQLITE_TEXT: {
                        auto text = sqlite3_column_text(statement.get(), i);
                        auto count = sqlite3_column_bytes(statement.get(), i);
                        cell =
                            Json(r, std::string_view(reinterpret_cast<const char*>(text), count));
                        break;
                    }
                    default:
                        throw std::runtime_error("Unexpected blob in Business-ID rows");
                    }
                    detail::model_put(value, sqlite3_column_name(statement.get(), i), cell);
                }
                values.emplace_back(std::move(value));
            }
            if (status != SQLITE_DONE) {
                throw std::runtime_error(sqlite3_errmsg(database));
            }
        }
        auto part = detail::model_json(r);
        detail::model_put(part, "present", present);
        detail::model_put(part, "rows", values);
        detail::model_put(output, name, part);
    }
    detail::model_put(output, "autocommit", sqlite3_get_autocommit(database) != 0);
    return output;
}

template <class T, class Request>
static Json save(UserContext& user_context, sqlite3* database, Request request, const Json& input) {
    auto r = user_context.memory_resource();
    if constexpr (std::same_as<T, Person>) {
        request.whoseIdIs(7);
    } else {
        request.withIdIs(7);
    }
    const auto& found = require_value(std::move(request)
                                          .comment("Read candidate mutation target")
                                          .purpose("Prepare candidate update")
                                          .executeForOne(user_context)
                                          .wait());
    if (!found) {
        throw std::runtime_error("Candidate save target is absent");
    }
    auto& entity = user_context.make<T>(*found);
    auto root = detail::clone_in(r, entity.root);
    auto key = entity.entity_key();
    auto candidate = text(field(input, "candidate"));
    if (candidate == "draft") {
        entity.updateStatusToDraft();
    } else if (candidate == "in_progress") {
        entity.updateStatusToInProgress();
    } else if (candidate == "done") {
        entity.updateStatusToDone();
    }
    auto descriptor = T::entity_descriptor(r);
    const auto& table = descriptor.table_name;
    auto fault = text(field(input, "fault"));
    if (fault == "conflict") {
        String statement("UPDATE ", r);
        statement += table;
        statement += " SET version=version+1 WHERE id=7";
        execute_fixture_sql(database, statement.c_str());
    } else if (fault == "trigger") {
        String statement("CREATE TRIGGER fixture_failure BEFORE UPDATE ON ", r);
        statement += table;
        statement += " BEGIN SELECT RAISE(ABORT,'candidate write failed'); END;";
        execute_fixture_sql(database, statement.c_str());
    }
    auto before = rows(r, database);
    const auto& outcome = AuditedSaveExt<T>::save(
                              std::move(entity).audit_as("Set known model candidate"), user_context)
                              .wait();
    Json saved(r), error(r);
    Json::Array diagnostics(r);
    if (outcome) {
        auto values = std::move(detail::clone_in(r, outcome.value())).into_values();
        Json::Object native(r);
        for (const auto& [name, value] : values.fields) {
            if (!name.starts_with('_')) {
                put(native, r, name, value.to_json_value(r));
            }
        }
        saved = Json(r, native);
    } else {
        error = Json(r, outcome.error().to_string(r));
        if (outcome.error().kind() == RuntimeError::Kind::Check) {
            for (const auto& diagnostic : outcome.error().check_results()) {
                diagnostics.emplace_back(
                    diagnostic.to_wire(r, JsonFieldNamingProfile::SnakeCase).to_json(r));
            }
        }
    }
    Json::Object out(r);
    put(out, r, "saved", std::move(saved));
    put(out, r, "error", std::move(error));
    put(out, r, "diagnostics", Json(r, diagnostics));
    put(out, r, "before", std::move(before));
    put(out, r, "after", rows(r, database));
    put(out, r, "pending", Json(r, bool(root.get(key, "status_id"))));
    return Json(r, out);
}

template <class Request>
static Json query(UserContext& user_context, Request request, const Json& input) {
    auto r = user_context.memory_resource();
    auto sqlite = text(field(input, "op")) == "sqlite";
    for (int index = 0; index < (!sqlite && std::get<bool>(field(input, "repeat").data) ? 2 : 1);
         ++index) {
        filter(request, input);
    }
    Json::Object out(r);
    if (!sqlite) {
        const auto& selection = request.query();
        Json::Array projection(r);
        for (const auto& name : selection.projection) {
            projection.emplace_back(name);
        }
        put(out, r, "projection", Json(r, projection));
        put(out,
            r,
            "filter",
            selection.predicate ? Json(r, debug_string(r, *selection.predicate)) : Json(r));
    } else {
        const auto& result = std::move(request)
                                 .orderByIdAsc()
                                 .comment("Candidate equality and inequality")
                                 .purpose("Read candidate rows")
                                 .executeForList(user_context)
                                 .wait();
        Json::Array ids(r);
        Json error(r);
        if (result) {
            for (const auto& entity : result.value().data) {
                ids.emplace_back(entity.id());
            }
        } else {
            error = Json(r, result.error().to_string(r));
        }
        put(out, r, "ids", Json(r, ids));
        put(out, r, "error", std::move(error));
    }
    return Json(r, out);
}

static Json observe(UserContext& user_context, const Json& input) {
    bool person = text(field(input, "model")) == "person";
    auto op = text(field(input, "op"));
    if (op == "model") {
        return person ? model<Person>(user_context, input)
                      : model<cpp_nullable_candidates_8_2_0::Document>(user_context, input);
    }
    sqlite3* database = nullptr;
    if (op == "sqlite" || op == "save") {
        auto executor = setup(user_context);
        database = user_context.get(executor).transport.connection().native_handle();
        execute_fixture_sql(
            database,
            R"SQL(INSERT INTO order_status_data(id,name,code,tenant,version) VALUES(999,'Unknown fixture','OTHER',1,1);
        INSERT INTO document_data(id,name,phase,tag,tenant,status,version,quantity,active) VALUES(7,'draft','Draft','red',1,NULL,3,7,1),(8,'next','InProgress','blue',1,22,4,7,1),(9,'done','done',NULL,1,2104194,5,7,1),(10,'unknown','other',NULL,1,999,6,7,1),(11,'literal','other','null',1,11,7,7,1);
        INSERT INTO person_data(id,name,phase,tenant,status,version,active) VALUES(7,'draft','Draft',1,NULL,3,1),(8,'next','InProgress',1,22,4,1),(9,'done','done',1,2104194,5,1),(10,'unknown','other',1,999,6,1),(11,'draft known','Draft',1,11,7,1);)SQL");
    }
    auto Q = user_context.queries<query_factory>();
    bool minimal = text(field(input, "entry")) == "minimal";
    if (op == "save") {
        if (person) {
            return save<Person>(
                user_context, database, minimal ? Q.peopleMinimal() : Q.people(), input);
        }
        return save<cpp_nullable_candidates_8_2_0::Document>(
            user_context, database, minimal ? Q.documentsMinimal() : Q.documents(), input);
    }
    if (person) {
        return query(user_context, minimal ? Q.peopleMinimal() : Q.people(), input);
    }
    return query(user_context, minimal ? Q.documentsMinimal() : Q.documents(), input);
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    const auto* path = std::getenv("TEAQL_GENERATED_NULLABLE_CANDIDATE_CASES");
    if (!path) {
        throw std::runtime_error("Require the complete current candidate corpus");
    }
    std::ifstream stream(path, std::ios::binary);
    String input(r);
    input.assign(std::istreambuf_iterator<char>(stream), {});
    auto corpus = Json::parse(r, input);
    if (!corpus ||
        text(field(*corpus, "schema")) != "teaql.cpp.generated_nullable_candidates_cases.v1") {
        throw std::runtime_error("Invalid current candidate corpus");
    }
    Json::Array cases(r);
    for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
        auto next_user_context = global.make_user_context();
        auto outcome = observe(*next_user_context, field(fixture, "input"));
        Json::Object row(r);
        put(row, r, "id", Json(r, field(fixture, "id")));
        put(row, r, "value", Json(r, outcome));
        cases.emplace_back(row);
    }
    Json::Object output(r);
    put(output, r, "input", Json(r, input));
    put(output, r, "cases", Json(r, cases));
    std::cout << Json(r, output).dump(r) << '\n';
}
