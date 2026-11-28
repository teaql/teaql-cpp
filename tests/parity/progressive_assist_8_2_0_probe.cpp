#include "../../measurements/migration/2026_11_23_rust_8_2_0/m6_progressive_assist_list_plain_examples.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sqlite3.h>

using namespace teaql;
namespace domain = cpp_request_execution_8_2_0;
namespace person_help = domain::assist_workflows::person;

static void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

static String read_fixture(Memory memory, const char* variable) {
    const auto* path = std::getenv(variable);
    check(path != nullptr, "Require the bound original physical fixture");
    std::ifstream stream(path, std::ios::binary);
    check(bool(stream), "Read the complete original physical fixture");
    String source(memory);
    source.assign(std::istreambuf_iterator<char>(stream), {});
    return source;
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext global;
        {
            auto user_context = global.make_user_context();
            auto r = user_context->memory_resource();
            auto connection = user_context->make_resource_ref<SqliteConnection>();
            auto* database = user_context->get(connection).native_handle();
            auto schema = read_fixture(r, "TEAQL_REQUEST_SCHEMA");
            auto rows = read_fixture(r, "TEAQL_REQUEST_ROWS");
            check(sqlite3_exec(database, schema.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK &&
                      sqlite3_exec(database, rows.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK,
                  "Load the authentic SQLite source fixture");
            domain::require_value(domain::serviceRuntimeFromConnection(*user_context, connection));
            user_context->with_active_root("Platform", 1);
            const auto& sparse = person_help::queryById(*user_context, 2);
            check(sparse.len() == 1, "The complete query action loads one requested identity");
            auto id = person_help::tryReadId(sparse[0]);
            check(id.isOk() && id.value().value() == 2,
                  "The emitted structured ID getter succeeds");
            auto log_count = user_context->sql_logs().size();
            auto missing = person_help::tryReadName(sparse[0]);
            check(missing.isErr(), "The emitted structured getter retains NotLoaded");
            auto wire = missing.error().to_wire(r);
            check(wire.instance_path == "/name",
                  "Structured diagnostics retain the model's missing JSON path");
            bool threw = false;
            try {
                (void)person_help::readName(sparse[0]);
            } catch (const ExpressionLogicError&) {
                threw = true;
            }
            check(threw && user_context->sql_logs().size() == log_count,
                  "Throwing and structured E reads issue no implicit SQL");
            auto encoded_sparse = person_help::encodePresentation(*user_context, sparse[0]);
            check(bool(encoded_sparse), "The emitted model-bound encoder accepts sparse data");
            auto decoded_sparse =
                person_help::decodePresentation(*user_context, encoded_sparse.value());
            check(bool(decoded_sparse) && person_help::tryReadName(decoded_sparse.value()).isErr(),
                  "The emitted decoder preserves omitted fields as NotLoaded");
            auto Q = user_context->queries<domain::query_factory>();
            check(person_help::tryReadOrdersSize(sparse[0]).isErr(),
                  "The emitted list example preserves an unloaded relation");
            const auto& graph = domain::require_value(
                Q.people()
                    .filterWithJson(R"({"id":2})")
                    .selectOrdersWith(Q.orders().orderByIdAsc())
                    .comment("Load the relation used by the current E Assist examples")
                    .purpose("Verify list size, first element and indexed expression reads")
                    .executeForOne(*user_context)
                    .wait());
            check(graph.has_value(), "The selected graph exists");
            check(person_help::tryReadOrdersSize(*graph).value().value() == 2 &&
                      person_help::tryReadFirstOrdersId(*graph).value().value() == 10 &&
                      person_help::tryReadOrdersIdAt(*graph, 1).value().value() == 12,
                  "Actual list Assist examples preserve order and distinct expression operations");
            auto outside = person_help::tryReadOrdersIdAt(*graph, 2);
            check(outside.isOk() && !outside.value().has_value(),
                  "A loaded list miss is an empty optional success");
            const auto& full = domain::require_value(
                Q.people()
                    .filterWithJson(R"({"id":2})")
                    .comment("Read the complete entity for the current Assist example")
                    .purpose("Verify native structured E and typed JSON guidance")
                    .executeForOne(*user_context)
                    .wait());
            check(full.has_value(), "The complete model exists");
            auto encoded = person_help::encodePresentation(*user_context, *full);
            check(bool(encoded), "The complete model encodes through the installed codec");
            auto decoded = person_help::decodePresentation(*user_context, encoded.value());
            check(bool(decoded) &&
                      person_help::tryReadName(decoded.value()).value().value() == "Alice",
                  "The actual emitted JSON example retains loaded business values");
        }
        check(global.live_user_bytes() == 0,
              "Destroy all borrowed examples before Context reclamation");
        std::cout << "Current progressive Assist passed\n";
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
