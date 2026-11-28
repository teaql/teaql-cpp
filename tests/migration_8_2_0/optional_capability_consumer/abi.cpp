#include <cstdint>
#include <memory_resource>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <variant>
#if defined(TEAQL_CONSUME_MODULES)
import teaql_provider_sqlite;
#else
#include <teaql/core.hpp>
#include <teaql/runtime.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/provider_sqlite/provider.hpp>
#endif

using KeyFactory = teaql::Result<teaql::ObjectKey, teaql::StorageError> (*)(teaql::Memory,
                                                                            std::string_view);
using ResponseFactory = teaql::Result<teaql::HttpResponse, teaql::HttpFailure> (*)(
    teaql::Memory, std::uint16_t, std::span<const std::uint8_t>, std::uint8_t);
const std::type_info& installed_key_type();
const std::type_info& installed_http_type();
KeyFactory installed_key_factory();
ResponseFactory installed_response_factory();

static_assert(std::is_same_v<teaql::ObjectKey, teaql::core::ObjectKey>);
static_assert(std::is_same_v<teaql::ObjectKey, teaql::core::object_storage::ObjectKey>);
static_assert(std::is_same_v<teaql::HttpCall, teaql::http::HttpCall>);
static_assert(std::is_same_v<teaql::HttpCall, teaql::runtime::HttpCall>);
static_assert(std::is_same_v<teaql::ObjectStorage, teaql::runtime::ObjectStorage>);

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    teaql::GlobalContext global;
    teaql::RuntimeLoggingOptions options(std::allocator_arg,
                                         teaql::Allocator(global.memory_resource()));
    options.environment.emplace(global.memory_resource());
    options.environment->emplace(teaql::String("TEAQL_LOG_ENDPOINT", global.memory_resource()),
                                 teaql::String("off", global.memory_resource()));
    auto& logger = global.make_resource<teaql::RuntimeLogger>(options);
    auto user_context = global.make_user_context(logger);
    auto memory = user_context->memory_resource();
    auto key = teaql::ObjectKey::create(memory, "PRIVATE-KEY");
    auto call = teaql::HttpCall::get(memory, "edge", "status", "read status", "check device");
    if (!key || !call || typeid(key.value()) != installed_key_type() ||
        typeid(call.value()) != installed_http_type() ||
        &teaql::ObjectKey::create != installed_key_factory() ||
        &teaql::HttpResponse::create != installed_response_factory()) {
        throw std::runtime_error("Installed header/import types or canonical functions differ");
    }
    if (teaql::debug_string(memory, key.value()) != "ObjectKey[masked]" ||
        teaql::as_str(teaql::StorageErrorCode::Io) != "Io" ||
        teaql::as_str(teaql::HttpFailure::Cancelled) != "HTTP cancelled") {
        throw std::runtime_error("Installed value/debug overloads are incomplete");
    }
    auto& connection = user_context->make_resource<teaql::SqliteConnection>();
    auto& executor = user_context->make<teaql::SqliteMutationExecutor>(connection);
    auto& query = user_context->make<teaql::CompiledQuery>();
    query.sql = "SELECT 42 AS answer";
    const auto& rows = executor.fetch_all_compact_sql(memory, query).wait().value();
    if (rows.size() != 1 || rows[0].get("answer")->try_u64() != 42 ||
        rows[0].memory_resource() != memory) {
        throw std::runtime_error("Installed provider/async/Core/runtime layers do not compose");
    }
    return 0;
}
