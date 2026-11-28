#include <cpp_request_delivery_8_2_0.hpp>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sqlite3.h>

using namespace teaql;
namespace domain = cpp_request_delivery_8_2_0;

static void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

static String fixture(Memory memory, const char* variable) {
    const auto* path = std::getenv(variable);
    check(path != nullptr, "Require the explicit delivery input");
    std::ifstream stream(path, std::ios::binary);
    check(bool(stream), "Read the retained delivery fixture");
    String result(memory);
    result.assign(std::istreambuf_iterator<char>(stream), {});
    return result;
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext global;
        {
            auto user_context = global.make_user_context();
            auto memory = user_context->memory_resource();
            auto connection = user_context->make_resource_ref<SqliteConnection>();
            auto* database = user_context->get(connection).native_handle();
            auto schema = fixture(memory, "TEAQL_REQUEST_SCHEMA");
            auto rows = fixture(memory, "TEAQL_REQUEST_ROWS");
            check(sqlite3_exec(database, schema.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK &&
                      sqlite3_exec(database, rows.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK,
                  "Initialize the explicit public-model SQLite fixture");
            auto original = domain::require_value(
                domain::serviceRuntimeFromConnection(*user_context, connection));
            user_context->with_active_root("Platform", 1);
            user_context->set_sql_log_options(SqlLogOptions::select_only());
            std::size_t callbacks = 0;
            using Executor = domain::ServiceRuntimeExecutor;
            Executor::QueryMetadataObserver observer(
                std::allocator_arg, Allocator(memory), [&](const ExecutionMetadata& metadata) {
                    check(metadata.backend == "sqlite", "Retain the actual provider metadata");
                    ++callbacks;
                });
            auto observed = user_context->make_ref<Executor>(
                user_context->get(original).with_query_metadata_observer(std::move(observer)));
            user_context->register_executor(observed);
            auto Q = user_context->queries<domain::query_factory>();
            auto people = Q.people().whoseIdIs(2).selectOrdersWith(Q.salesOrders().orderByIdAsc());
            const auto& loaded =
                domain::require_value(people.comment("Load a person and the selected sales orders")
                                          .purpose("Verify generated list and relation delivery")
                                          .executeForList(*user_context)
                                          .wait());
            check(loaded.len() == 1 && loaded[0].name() == "Alice" &&
                      domain::E::person(loaded[0]).getOrders().size().tryEval().value().value() ==
                          2,
                  "Generated list and E retain actual selected relation rows");
            const auto& order =
                domain::require_value(Q.salesOrders()
                                          .withIdIs(10)
                                          .comment("Read one sales order")
                                          .purpose("Verify generated one-result delivery")
                                          .executeForOne(*user_context)
                                          .wait());
            check(order && order->code() == "Alpha-10", "Generated one returns the physical row");
            const auto& sparse =
                domain::require_value(Q.peopleMinimal()
                                          .whoseIdIs(2)
                                          .comment("Read only a person identity")
                                          .purpose("Verify omitted fields remain explicit")
                                          .executeForOne(*user_context)
                                          .wait());
            check(bool(sparse), "The identity projection exists");
            auto query_count = user_context->sql_logs().size();
            auto missing = domain::E::person(*sparse).getName().tryEval();
            check(missing.isErr() && missing.error().to_wire(memory).instance_path == "/name",
                  "Current generated structured E retains NotLoaded");
            auto encoded = user_context->encode_entity_json(
                loaded[0], domain::generatedJsonFieldNamingProfile());
            check(bool(encoded), "The installed model encodes the loaded graph");
            auto decoded = user_context->decode_entity_json<domain::Person>(
                encoded.value(), domain::generatedJsonFieldNamingProfile());
            check(bool(decoded) && decoded.value().name() == "Alice" &&
                      user_context->sql_logs().size() == query_count,
                  "Model-bound JSON and E reads do not execute implicit SQL");
            const auto& handle = domain::require_value(
                Q.peopleMinimal()
                    .orderByIdAsc()
                    .limit(100)
                    .stream(1)
                    .comment("Stream visible person identities")
                    .purpose("Verify the generated stream entry and cursor completion")
                    .executeForStream(*user_context)
                    .wait());
            auto& stream = handle.get();
            std::array<std::uint64_t, 2> ids{};
            std::size_t count = 0;
            while (auto* row = stream.wait_next()) {
                check(count < ids.size(), "The bounded live population contains two people");
                ids[count++] = domain::require_value(*row).id();
            }
            check(count == 2 && ids == std::array<std::uint64_t, 2>{2, 3} && callbacks > 0,
                  "The stream omits deleted rows and releases its provider cursor");
        }
        check(global.live_user_bytes() == 0, "Delivery results release their entire User Context");
        std::pmr::set_default_resource(previous);
        std::cout << "Current generated query delivery workflow passed\n";
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
