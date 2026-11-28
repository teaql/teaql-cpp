#include <teaql/runtime.hpp>
#include <teaql/runtime/detail/audit_privacy.hpp>
#include <teaql/provider_sqlite/provider.hpp>
#include <teaql/provider_sqlite/detail/bindings.hpp>
#include <teaql/provider_sqlite/detail/decoding.hpp>
#include <teaql/provider_sqlite/detail/schema.hpp>
#include <teaql/core/detail/binary.hpp>
#include <teaql/core/detail/debug.hpp>
#include "../../tests/support/provider_sqlite_fixture.hpp"
#include <array>
#include <iostream>

using namespace teaql;
using sqlite_fixture::check;

namespace {
constexpr std::array<std::uint8_t, 3> payload{0, 0xff, 0x27};

bool same_bytes(const Value& value, std::span<const std::uint8_t> expected) {
    auto actual = value.try_binary();
    return actual && std::ranges::equal(*actual, expected);
}

void value_contract() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    Value value(resource, std::span(payload));
    check(same_bytes(value, payload) && !value.is_null() && !value.try_text() && !value.try_i64() &&
              !value.try_bool() && !value.as_list(),
          "Binary remains a distinct opaque scalar without text or list coercion");
    check(value.to_json_value(resource) == Json(resource, "AP8n") &&
              detail::debug_value(resource, value) == "Binary([0, 255, 39])",
          "Binary uses canonical Base64 JSON and Rust byte-vector Debug");
    check(Value(resource, TypedNull{DataType::Binary}).is_null() &&
              !Value(resource, TypedNull{DataType::Binary}).try_binary() &&
              !Value(resource, "AP8n").try_binary(),
          "Typed NULL and ordinary Base64-looking text never become Binary");
    auto literal = render_sql_value(resource, value, DatabaseKind::Sqlite);
    check(literal && literal.value() == "X'00ff27'",
          "SQLite diagnostics render exact byte literals without UTF-8 conversion");
}

void base64_contract() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    constexpr std::array<std::pair<std::string_view, std::string_view>, 8> fixtures{{
        {"", ""},
        {"Zg==", "f"},
        {"Zm8=", "fo"},
        {"Zm9v", "foo"},
        {"Zm9vYg==", "foob"},
        {"Zm9vYmE=", "fooba"},
        {"Zm9vYmFy", "foobar"},
        {"AP8n", std::string_view("\0\xff'", 3)},
    }};
    for (const auto& [encoded, bytes] : fixtures) {
        auto value = Value::binary_from_base64(resource, encoded);
        check(value &&
                  same_bytes(*value,
                             std::span(reinterpret_cast<const std::uint8_t*>(bytes.data()),
                                       bytes.size())) &&
                  value->to_json_value(resource) == Json(resource, encoded),
              "Standard Base64 decodes exact bytes and re-encodes canonically");
    }
    for (auto invalid : {"Z",
                         "Zg",
                         "Zg=",
                         "Zh==",
                         "Zm9=",
                         "Zm=v",
                         "=m9v",
                         "Zg===",
                         "Zg==AAAA",
                         "Zg==\n",
                         " Zg==",
                         "Zg== ",
                         "____",
                         "----",
                         "===="}) {
        check(!Value::binary_from_base64(resource, invalid),
              "Reject missing/extra padding, trailing bits, whitespace and URL alphabet");
    }
}

void ownership_contract() {
    GlobalContext global;
    const auto destination = global.memory_resource();
    Value* retained = nullptr;
    Value* foreign_move = nullptr;
    {
        auto user_context = global.make_user_context();
        auto resource = user_context->memory_resource();
        Value::Binary bytes(65536, 0xff, resource);
        auto* source = bytes.data();
        Value moved(resource, std::move(bytes));
        check(moved.try_binary()->data() == source,
              "A same-domain move transfers the byte allocation");
        Value::List list(resource);
        list.emplace_back(moved);
        Value::Object object(resource);
        object.emplace(String("payloads", resource), Value(resource, std::move(list)));
        retained = &global.make<Value>(object);
        foreign_move = &global.make<Value>(std::move(moved));
        check(foreign_move->try_binary()->data() != source &&
                  same_bytes(moved, *foreign_move->try_binary()),
              "An explicit cross-domain move copies and preserves the borrowed source");
    }
    const auto& nested = retained->as_object()->at("payloads").as_list()->front();
    check(nested.try_binary()->size() == 65536 && nested.try_binary()->front() == 0xff &&
              nested.memory_resource() == destination &&
              std::get<Value::Binary>(nested.data).get_allocator().resource() == destination &&
              foreign_move->try_binary()->back() == 0xff && global.live_user_bytes() == 0,
          "Nested bytes and explicit copies survive source close entirely in Global scope");
}

void sqlite_contract() {
    GlobalContext global;
    auto& connection = global.make_resource<sqlite_fixture::Connection>();
    auto& statement = global.make_resource<sqlite_fixture::Statement>(
        connection, "SELECT ? AS payload, ? AS empty_payload, ? AS missing_payload");
    {
        auto user_context = global.make_user_context();
        auto resource = user_context->memory_resource();
        Vector<Value> inputs(resource);
        inputs.emplace_back(std::span(payload));
        inputs.emplace_back(Value::Binary(resource));
        inputs.emplace_back(TypedNull{DataType::Binary});
        auto bindings = detail::bind_values(resource, inputs);
        check(bindings &&
                  std::get<Value::Binary>(bindings.value()[0].data).get_allocator().resource() ==
                      resource,
              "Converted native bindings retain the explicit User allocation domain");
        auto copied = detail::clone_in(global.memory_resource(), bindings.value());
        check(std::get<Value::Binary>(copied[0].data).get_allocator().resource() ==
                  global.memory_resource(),
              "Binding copies propagate their destination allocator into bytes");
        check(bool(detail::bind_statement(resource, *statement.handle, bindings.value())),
              "Bind opaque bytes, empty BLOB and typed NULL");
    }
    check(sqlite3_step(statement.handle) == SQLITE_ROW &&
              sqlite3_column_type(statement.handle, 0) == SQLITE_BLOB &&
              sqlite3_column_type(statement.handle, 1) == SQLITE_BLOB &&
              sqlite3_column_bytes(statement.handle, 1) == 0 &&
              sqlite3_column_type(statement.handle, 2) == SQLITE_NULL,
          "SQLite copies survive source reclamation and distinguish empty BLOB from NULL");
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto& layout = user_context->make<detail::SqliteRowLayout>(*statement.handle);
    auto decoded = detail::decode_sqlite_row(resource, *statement.handle, layout);
    check(decoded && same_bytes(*decoded.value().get("payload"), payload) &&
              decoded.value().get("empty_payload")->try_binary()->empty() &&
              decoded.value().get("missing_payload")->is_null(),
          "Native BLOB storage decodes exact non-UTF8 and embedded-zero bytes");
    connection.execute("CREATE TABLE packets(id INTEGER PRIMARY KEY, payload BLOB, label TEXT)");
    auto& insert = user_context->make_resource<sqlite_fixture::Statement>(
        connection, "INSERT INTO packets VALUES(1, ?, 'AP8n')");
    Value::Binary large(65536, 0xff, resource);
    large[32768] = 0;
    Vector<Value> inputs(resource);
    inputs.emplace_back(large);
    auto bindings = detail::bind_values(resource, inputs);
    check(bindings && bool(detail::bind_statement(resource, *insert.handle, bindings.value())) &&
              sqlite3_step(insert.handle) == SQLITE_DONE,
          "Persist a large binary payload through the native binding path");
    auto& select = user_context->make_resource<sqlite_fixture::Statement>(
        connection, "SELECT payload, label FROM packets");
    auto& selected_layout = user_context->make<detail::SqliteRowLayout>(*select.handle);
    check(sqlite3_step(select.handle) == SQLITE_ROW, "Select the persisted payload");
    auto row = detail::decode_sqlite_row(resource, *select.handle, selected_layout);
    check(row && same_bytes(*row.value().get("payload"), large) &&
              row.value().get("label")->try_text() == "AP8n" &&
              !row.value().get("label")->try_binary(),
          "BLOB round trips independently of Base64-looking declared TEXT");
}

void metadata_contract() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    EntityDescriptor descriptor(std::allocator_arg, Allocator(resource), "Packet");
    auto& property = descriptor.property("payload", DataType::Binary);
    SqliteDialect dialect;
    check(dialect.schema_type_sql(resource, DataType::Binary, property) == "BLOB" &&
              detail::sqlite_type_family(resource, "blob") == "blob",
          "Binary metadata maps to SQLite's BLOB storage family");
    detail::ensure_sqlite_column_compatibility(resource, descriptor, property, "BLOB", true);
    bool rejected = false;
    try {
        detail::ensure_sqlite_column_compatibility(resource, descriptor, property, "TEXT", true);
    } catch (const MutationExecutorError&) {
        rejected = true;
    }
    check(rejected, "Schema compatibility refuses silent Binary-to-TEXT changes");
    const std::array<DynamicPropertyDefinitions::Field, 1> definitions{
        {{"_payload", DataType::Binary}}};
    auto dynamic = DynamicPropertyDefinitions::from_fields(resource, definitions);
    check(dynamic &&
              dynamic.value().validate_value("_payload", Value(resource, std::span(payload))) &&
              !dynamic.value().validate_value("_payload", Value(resource, "AP8n")),
          "Declared dynamic Binary properties reject textual lookalikes");
}

void json_contract() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto& metadata = user_context->make<InMemoryMetadataStore>();
    EntityDescriptor descriptor(std::allocator_arg, Allocator(resource), "Packet");
    descriptor.property("payload", DataType::Binary);
    descriptor.property("label", DataType::Text);
    metadata.register_entity(std::move(descriptor));
    user_context->set_metadata(*user_context, metadata);
    detail::JsonReadSession session(*user_context);
    for (auto text : {R"({"payload":"AP8n","label":"AP8n"})",
                      R"({"payload":""})",
                      R"({"payload":null})",
                      "{}"}) {
        auto input = Json::parse(resource, text);
        std::optional<EntityRuntimeState> state;
        auto decoded = session.decode(*user_context->entity("Packet"), *input, false, state);
        check(bool(decoded),
              "Model-bound JSON admits canonical Binary, empty, null and omitted fields");
        if (text == std::string_view("{}")) {
            check(!decoded.value().get("payload"), "Omitted Binary fields remain unloaded");
        }
        if (auto* label = decoded.value().get("label")) {
            check(label->try_text() == "AP8n" &&
                      same_bytes(*decoded.value().get("payload"), payload),
                  "Only declared Binary metadata authorizes Base64 decoding");
        }
    }
    for (auto text : {R"({"payload":"Zh=="})",
                      R"({"payload":[0,255,39]})",
                      R"({"payload":7})",
                      R"({"payload":{}})"}) {
        auto input = Json::parse(resource, text);
        std::optional<EntityRuntimeState> state;
        auto decoded = session.decode(*user_context->entity("Packet"), *input, false, state);
        check(!decoded &&
                  decoded.error().message == "JSON_ENTITY_INPUT: invalid field type: payload",
              "Invalid Binary JSON fails with a canonical field diagnostic without its input");
    }
}

void dynamic_storage_contract() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    const auto resource = user_context->memory_resource();
    auto& connection = user_context->make_resource<SqliteConnection>();
    auto& provider = user_context->make<SqliteMutationExecutor>(connection);
    check(bool(provider.ensure_schema(resource).wait()), "Initialize governed dynamic storage");
    const std::array definitions{
        DynamicFieldDefinitions::Field{"payload", DataType::Binary},
        DynamicFieldDefinitions::Field{"empty", DataType::Binary},
        DynamicFieldDefinitions::Field{"absent", DataType::Binary},
    };
    auto result = DynamicFieldDefinitions::from_fields(resource, "Packet", "v1", definitions);
    check(bool(result), "Create trusted Binary definitions");
    auto& schema = user_context->make<DynamicFieldDefinitions>(std::move(result).value());
    auto selection = DynamicFieldSelection::all(resource);
    auto read = QueryIntent::create(resource, "read binary extensions", "verify exact storage");
    auto reason = MutationIntent::create(resource, "persist binary extensions");
    DynamicFieldWrite::Changes changes(resource);
    changes.emplace(String("payload", resource),
                    DynamicFieldMutation::set(resource, Value(resource, std::span(payload))));
    changes.emplace(String("empty", resource),
                    DynamicFieldMutation::set(resource, Value(resource, Value::Binary(resource))));
    changes.emplace(
        String("absent", resource),
        DynamicFieldMutation::set(resource, Value(resource, TypedNull{DataType::Binary})));
    Vector<DynamicFieldWrite> writes(resource);
    writes.emplace_back("edge", schema, 1, changes);
    auto& transaction = provider.begin_sql(resource).wait().value().get();
    auto* store = transaction.dynamic_field_store();
    check(store && bool(store->apply_writes(resource, writes, reason.value()).wait()),
          "Transaction-bound provider writes Binary dynamic fields");
    check(bool(transaction.commit_sql(resource).wait()), "Commit Binary extensions");
    const std::array<std::uint64_t, 1> ids{1};
    auto& loaded =
        provider.load_values(resource, "edge", schema, ids, selection, read.value()).wait();
    check(loaded && same_bytes(loaded.value().at(1).at("payload"), payload) &&
              loaded.value().at(1).at("empty").try_binary()->empty() &&
              loaded.value().at(1).at("absent").is_null(),
          "Dynamic JSON storage preserves Binary, empty bytes and explicit NULL distinctly");
    check(sqlite3_exec(
              connection.native_handle(),
              "UPDATE teaql_dynamic_field_storage_v1 SET payload='\"Zh==\"' WHERE code='payload'",
              nullptr,
              nullptr,
              nullptr) == SQLITE_OK,
          "Inject noncanonical Base64 into the retained dynamic storage row");
    auto& corrupted =
        provider.load_values(resource, "edge", schema, ids, selection, read.value()).wait();
    check(!corrupted && corrupted.error().code == "DYNAMIC_FIELD_INVALID_STORAGE" &&
              corrupted.error().field == "payload",
          "Provider rejects corrupted Binary storage with a field-only diagnostic");
}

void identities_contract() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    Value first(resource, std::span(payload));
    constexpr std::array<std::uint8_t, 3> other{0, 0xff, 0x28};
    Value second(resource, std::span(other));
    check(detail::list_id_key(resource, first) == "binary:[00, ff, 27]" &&
              EntityKey(std::allocator_arg, Allocator(resource), "Packet", first) !=
                  EntityKey(std::allocator_arg, Allocator(resource), "Packet", second),
          "Binary identities preserve every byte and avoid list/text identity collisions");
    Record fields(resource);
    fields.emplace(String("payload", resource), Value(resource, first));
    CompactRow row(std::allocator_arg, Allocator(resource), fields);
    auto expression = Expr::binary(
        Expr::column(resource, "payload"), BinaryOp::Lt, Expr::value(resource, second));
    check(ExprEvaluator::eval(resource, expression, row),
          "In-memory Binary ordering uses unsigned lexicographic byte order");
}

void privacy_contract() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    constexpr std::string_view secret = "BINARY-SECRET";
    Value value(resource,
                std::span(reinterpret_cast<const std::uint8_t*>(secret.data()), secret.size()));
    constexpr std::array<std::string_view, 4> representations{
        "BINARY-SECRET",
        "42494e4152592d534543524554",
        "[66, 73, 78, 65, 82, 89, 45, 83, 69, 67, 82, 69, 84]",
        "QklOQVJZLVNFQ1JFVA==",
    };
    Vector<String> collected(resource);
    detail::collect_binary_strings(*value.try_binary(), collected);
    check(std::ranges::equal(collected, representations),
          "Binary privacy collects the four independently specified representations");
    Vector<String> invalid_utf8(resource);
    detail::collect_binary_strings(payload, invalid_utf8);
    check(invalid_utf8.size() == 3 && invalid_utf8[0] == "00ff27" &&
              invalid_utf8[1] == "[0, 255, 39]" && invalid_utf8[2] == "AP8n",
          "Non-UTF8 bytes have hex, byte-vector and Base64 forms without lossy text decoding");
    SqlLogEntry entry(std::allocator_arg, Allocator(resource));
    entry.sql = "SELECT ?";
    entry.params.emplace_back(value);
    entry.log_context.database_kind.emplace("sqlite", resource);
    entry.log_context.generated_sql = true;
    entry.log_context.parameter_policies.push_back(SqlParameterLogPolicy::Masked);
    entry.comment.emplace("Inspect private payload", resource);
    for (const auto& text : representations) {
        *entry.comment += text;
    }
    entry.log_context.intent_redactions =
        SqlIntentRedactions::from_bindings(resource, entry.log_context, entry.params, entry.sql);
    auto safe = detail::sql_entry_projection(resource, entry, false);
    check(safe.params[0].try_text() == "[REDACTED]" &&
              safe.debug_sql.find("MASKED; NOT REPLAYABLE") != String::npos,
          "Binary masking redacts the entire payload and labels diagnostics non-replayable");
    for (const auto& text : representations) {
        check(safe.comment->find(text) == String::npos && safe.debug_sql.find(text) == String::npos,
              "Safe intent and SQL cannot leak raw, hexadecimal, decimal-vector or Base64 bytes");
    }
    check(same_bytes(entry.params[0], *value.try_binary()),
          "Privacy projection never mutates business execution bytes");
    Record fields(resource);
    fields.emplace(String("access_token", resource), Value(resource, value));
    auto event = RawAuditEvent::created(resource, "Packet", fields);
    auto debug = detail::audit_event_projection(resource, event, true);
    check(debug.values.at("access_token").try_text() == "[REDACTED]",
          "Credential Binary remains protected even with diagnostic plaintext permission");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        if (argc != 2) {
            throw std::invalid_argument("Specify one Binary contract");
        }
        auto contract = std::string_view(argv[1]);
        if (contract == "value") {
            value_contract();
        } else if (contract == "base64") {
            base64_contract();
        } else if (contract == "ownership") {
            ownership_contract();
        } else if (contract == "sqlite") {
            sqlite_contract();
        } else if (contract == "metadata") {
            metadata_contract();
        } else if (contract == "json") {
            json_contract();
        } else if (contract == "identities") {
            identities_contract();
        } else if (contract == "dynamic_storage") {
            dynamic_storage_contract();
        } else if (contract == "privacy") {
            privacy_contract();
        } else {
            throw std::invalid_argument("Unknown Binary contract");
        }
        std::cout << "Rust 8.2.0 Binary contract passed: " << contract << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
