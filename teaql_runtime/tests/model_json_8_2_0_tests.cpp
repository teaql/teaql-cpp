#include "../../tests/support/model_json_8_2_0_fixture.hpp"
#include <teaql/runtime/detail/entity_json.hpp>
#include <cmath>
#include <iostream>
#include <limits>
#if defined(__unix__)
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace teaql;
namespace fixture = model_json_fixture;
using JsonModel = entity_json::Model;
using JsonError = entity_json::Error;
using Type = entity_json::Kind::Type;

namespace {
constexpr std::array profiles{JsonFieldNamingProfile::CamelCase,
                              JsonFieldNamingProfile::SnakeCase,
                              JsonFieldNamingProfile::PascalCase};

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

Json json(Memory r, std::string_view text) {
    auto result = Json::parse(r, text);
    check(bool(result), "Expected valid JSON fixture");
    return std::move(*result);
}

const Json& get(const Json& value, std::string_view name) {
    const auto* object = std::get_if<Json::Object>(&value.data);
    check(object != nullptr, "Expected a JSON object");
    auto field = object->find(name);
    check(field != object->end(), "Expected a selected JSON field");
    return field->second;
}

bool has(const Json& value, std::string_view name) {
    const auto* object = std::get_if<Json::Object>(&value.data);
    return object && object->contains(name);
}

void error(const JsonError& value, std::string_view code, std::string_view path) {
    const auto r = value.memory_resource();
    check(value.code == code && value.instance_path == path,
          "Wire rejection retains the original structured code and instance path");
    check(value.to_string(r).find("PRIVATE-CANARY") == String::npos &&
              value.to_wire(r).dump(r).find("PRIVATE-CANARY") == String::npos,
          "Wire diagnostics must not echo rejected business values");
}

fixture::Probe& native(UserContext& user_context) {
    const auto r = user_context.memory_resource();
    Record values(r);
    auto put = [&](std::string_view name, Value value) {
        values.emplace(String(name, r), std::move(value));
    };
    put("id", Value(r, UINT64_MAX));
    put("version", Value(r, std::int64_t(-2)));
    put("reference_code", Value(r));
    put("count", Value(r, std::int64_t(42)));
    put("long_value", Value(r, INT64_MAX));
    put("amount", Value(r, *Decimal::parse("3.50")));
    put("flag", Value(r, true));
    put("ratio", Value(r, 0.1));
    put("weight", Value(r, 1.25));
    put("day", Value(r, *Date::parse("2024-02-29")));
    put("clock", Value(r, "12:34:56.123456789"));
    put("at", Value(r, Timestamp(1709208000789)));
    put("raw", Value(r, json(r, R"({"ok":true})")));
    put("root_record_id", Value(r));
    return user_context.make<fixture::Probe>(CompactRow(std::allocator_arg, Allocator(r), values));
}

void scalar_round_trip() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    fixture::install(*user_context);
    const auto r = user_context->memory_resource();
    auto& value = native(*user_context);
    const auto before = value.row.into_map(r);
    for (auto profile : profiles) {
        auto encoded = user_context->encode_entity_json(value, profile);
        check(bool(encoded), "Typed native scalars encode with every naming profile");
        auto document = json(r, encoded.value());
        check(get(document, json_field_name(r, "id", profile)) == Json(r, "18446744073709551615") &&
                  get(document, json_field_name(r, "version", profile)) == Json(r, "-2") &&
                  get(document, json_field_name(r, "long_value", profile)) ==
                      Json(r, "9223372036854775807") &&
                  get(document, json_field_name(r, "amount", profile)) == Json(r, "3.50") &&
                  get(document, json_field_name(r, "at", profile)) ==
                      Json(r, "2024-02-29T12:00:00.789Z"),
              "IDs, Long, Decimal and instants preserve exact model-owned wire representations");
        auto decoded = user_context->decode_entity_json<fixture::Probe>(encoded.value(), profile);
        check(bool(decoded) && decoded.value().id_value().try_u64() == UINT64_MAX &&
                  decoded.value().row.get("long_value")->try_i64() == INT64_MAX &&
                  decoded.value().row.get("amount")->try_decimal() == Decimal::parse("3.50"),
              "Typed hydration retains scalar endpoints and Decimal scale");
        auto again = user_context->encode_entity_json(decoded.value(), profile);
        check(again && json(r, again.value()) == document,
              "The real Context decoder and typed carrier round trip the selected document");
    }
    check(value.row.into_map(r) == before && value.state.current_change_set().changes().empty(),
          "Presentation encoding never consumes or mutates the source business object");
}

void sparse_batch() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& model = fixture::install(*user_context);
    const auto r = user_context->memory_resource();
    auto sparse = user_context->decode_entity_json<fixture::Probe>(
        R"({"referenceCode":null,"count":0})", profiles[0]);
    check(sparse && sparse.value().is_field_loaded("count") &&
              sparse.value().is_field_loaded("reference_code") &&
              !sparse.value().is_field_loaded("long_value"),
          "Projection omissions remain distinct from selected NULL and zero");
    auto encoded = user_context->encode_entity_json(sparse.value(), profiles[0]);
    check(encoded && json(r, encoded.value()) == json(r, R"({"referenceCode":null,"count":0})"),
          "Sparse output must not manufacture default identity or omitted scalar fields");
    auto batch = model.deserialize_many<fixture::Root>(
        *user_context,
        R"([{"id":"1","version":"2","displayName":"First"},{"id":"1","version":"2","displayName":"Second"}])",
        profiles[0]);
    check(batch && batch.value().size() == 2, "Batch hydration retains input order");
    EntityKey key(std::allocator_arg, Allocator(r), "WireRoot", Value(r, std::uint64_t(1)));
    batch.value()[0].state.set(key, "display_name", Value(r, "Edited"));
    check(batch.value()[0].state.get(key, "display_name").has_value() &&
              !batch.value()[1].state.get(key, "display_name"),
          "Equal IDs in separate top-level presentation objects do not share mutation ledgers");
}

void duplicate_keys() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& model = fixture::install(*user_context);
    for (auto payload : {R"({"referenceCode":"first","referenceCode":"PRIVATE-CANARY"})",
                         R"({"referenceCode":"first","reference_code":"PRIVATE-CANARY"})",
                         R"({"rootRecord":"1","root_record":"1"})",
                         R"({"referenceCode":"first","\u0072eferenceCode":"PRIVATE-CANARY"})"}) {
        auto result =
            model.decode_values(user_context->memory_resource(), "WireProbe", payload, profiles[0]);
        check(!result, "Duplicate native/rendered/escaped aliases must reject");
        check(result.error().code == "WIRE_FIELD_COLLISION",
              "Duplicate aliases report a field collision");
    }
    auto nested = model.decode_values(user_context->memory_resource(),
                                      "WireProbe",
                                      R"({"raw":{"nested":[{"a":1,"a":"PRIVATE-CANARY"}]}})",
                                      profiles[0]);
    check(!nested, "JSON-valued fields retain duplicate evidence");
    error(nested.error(), "WIRE_FIELD_COLLISION", "/raw/nested/0/a");
    auto precedence = model.decode_values(
        user_context->memory_resource(), "WireProbe", R"({"unknown":1,"unknown":2})", profiles[0]);
    check(!precedence, "Unknown fields reject before a later duplicate is interpreted");
    error(precedence.error(), "WIRE_UNKNOWN_FIELD", "/unknown");
}

void wrong_names() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    fixture::install(*user_context);
    for (auto payload : {R"({"ReferenceCode":"PRIVATE-CANARY"})",
                         R"({"root_record_id":1})",
                         R"({"unknown":"PRIVATE-CANARY"})",
                         R"({"#code":"PRIVATE-CANARY"})"}) {
        auto result = user_context->decode_entity_json<fixture::Probe>(payload, profiles[0]);
        check(!result && result.error().code == "WIRE_UNKNOWN_FIELD",
              "Unknown, wrong-profile and storage-only keys reject");
        check(result.error().to_string(user_context->memory_resource()).find("PRIVATE-CANARY") ==
                  String::npos,
              "Unknown-field errors do not echo their values");
    }
}

void invalid_scalars() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    fixture::install(*user_context);
    const auto r = user_context->memory_resource();
    for (auto [field, value] : {std::pair("longValue", "9223372036854775808"),
                                std::pair("id", "18446744073709551616"),
                                std::pair("version", "01"),
                                std::pair("amount", "0.12345678901234567890123456789"),
                                std::pair("amount", "1e3"),
                                std::pair("amount", "PRIVATE-CANARY"),
                                std::pair("day", "2023-02-29"),
                                std::pair("day", "2024-02-29T00:00:00Z"),
                                std::pair("clock", "24:00:00"),
                                std::pair("clock", "23:59:60"),
                                std::pair("clock", "12:34:56+08:00"),
                                std::pair("at", "2024-01-01T00:00:00.123456Z"),
                                std::pair("at", "2024-12-31T23:59:60Z")}) {
        Json::Object input(r);
        input.emplace(field, Json(r, value));
        auto result =
            user_context->decode_entity_json<fixture::Probe>(Json(r, input).dump(r), profiles[0]);
        check(!result, "Invalid logical scalar text must reject before hydration");
        String path("/", r);
        path += field;
        check(result.error().instance_path == path,
              "Scalar diagnostics identify the actual wire spelling");
        check(result.error().to_wire(r).dump(r).find("PRIVATE-CANARY") == String::npos,
              "Rejected scalar values remain private");
    }
    for (auto payload : {R"({"longValue":9007199254740992})",
                         R"({"id":9007199254740992})",
                         R"({"count":2147483648})",
                         R"({"count":1.1})",
                         R"({"count":"1"})",
                         R"({"amount":0.1})",
                         R"({"weight":1e40})",
                         R"({"flag":0})",
                         R"({"count":null})"}) {
        check(!user_context->decode_entity_json<fixture::Probe>(payload, profiles[0]),
              "Unsafe numeric, coercible and nonnullable carriers reject");
    }
}

void temporal() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    fixture::install(*user_context);
    const auto r = user_context->memory_resource();
    auto value = user_context->decode_entity_json<fixture::Probe>(
        R"({"at":"2024-02-29T20:00:00.789+08:00","clock":"12:34:56.1","count":2147483647,"longValue":"9223372036854775807","amount":"3.50"})",
        profiles[0]);
    check(value && value.value().row.get("at")->try_timestamp() == Timestamp(1709208000789) &&
              value.value().row.get("clock")->try_text() == "12:34:56.100",
          "Offsets normalize to UTC while Time preserves its nanosecond display contract");
    auto encoded = user_context->encode_entity_json(value.value(), profiles[0]);
    check(encoded && get(json(r, encoded.value()), "at") == Json(r, "2024-02-29T12:00:00.789Z"),
          "DateTime writes exactly millisecond RFC3339 UTC");
    auto unicode_offset = user_context->decode_entity_json<fixture::Probe>(
        R"({"at":"2024-02-29T12:00:00−08:00"})", profiles[0]);
    check(unicode_offset &&
              unicode_offset.value().row.get("at")->try_timestamp() == Timestamp(1709236800000),
          "The model codec retains the reference parser's Unicode minus offset");
    for (auto payload :
         {R"({"at":"2024-01-01T00:00:00.000001Z"})", R"({"at":"0000-01-01T00:00:00Z"})"}) {
        auto invalid = user_context->decode_entity_json<fixture::Probe>(payload, profiles[0]);
        check(!invalid, "Temporal values outside the wire precision/domain reject");
        error(invalid.error(), "WIRE_TEMPORAL_PRECISION", "/at");
    }
}

void aliases() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    fixture::install(*user_context);
    const auto r = user_context->memory_resource();
    auto& value = native(*user_context);
    value.properties.emplace(String("total", r), Value(r));
    value.properties.emplace(String("rows", r), Value(r, std::int64_t(0)));
    value.properties.emplace(String("reference_code", r), Value(r, "derived"));
    value.properties.emplace(String("_known", r), Value(r, false));
    const auto before = clone_record(r, value.properties);
    for (auto profile : profiles) {
        auto encoded = user_context->encode_entity_json(value, profile);
        check(bool(encoded),
              "Runtime presentation aliases normalize only under strict wire traversal");
        auto document = json(r, encoded.value());
        check(get(document, "_total") == Json(r) && get(document, "_rows") == Json(r, 0) &&
                  get(document, "_known") == Json(r, false) &&
                  get(document, "_reference_code") == Json(r, "derived") &&
                  get(document, json_field_name(r, "reference_code", profile)) == Json(r) &&
                  !has(document, "total"),
              "Alias NULL, zero, false and fixed-field namespaces remain distinct");
    }
    check(value.properties == before, "Alias normalization is a presentation view, not a mutation");
    EntityJsonTraversal legacy(std::allocator_arg, Allocator(r));
    auto plain = value.borrowed_json(r, legacy);
    check(plain && has(*plain, "total"), "Legacy presentation retains authentic alias spelling");
}

void alias_collisions() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    fixture::install(*user_context);
    const auto r = user_context->memory_resource();
    for (auto name :
         {"total", "comment", "dirty_fields", "original_values", "is_new", "is_deleted"}) {
        auto& value = native(*user_context);
        value.properties.emplace(String(name, r), Value(r, "PRIVATE-CANARY"));
        if (name == std::string_view("total")) {
            value.properties.emplace(String("_total", r), Value(r, std::int64_t(0)));
        }
        auto result = user_context->encode_entity_json(value, profiles[0]);
        check(!result, "Conflicting and runtime-reserved query aliases reject");
        error(result.error(), "WIRE_FIELD_COLLISION", "");
    }
}

void nonfinite_and_dynamic() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    fixture::install(*user_context);
    const auto r = user_context->memory_resource();
    for (double number : {std::numeric_limits<double>::quiet_NaN(),
                          std::numeric_limits<double>::infinity(),
                          -std::numeric_limits<double>::infinity()}) {
        auto& value = native(*user_context);
        value.row.insert(String("ratio", r), Value(r, number));
        auto result = user_context->encode_entity_json(value, profiles[0]);
        check(!result, "Original floating carriers are checked before any JSON null conversion");
        error(result.error(), "WIRE_INVALID_TYPE", "/ratio");
    }
    for (const Value& value : {Value(r, Decimal::from_i64(1)),
                               Value(r, Timestamp(0)),
                               Value(r, TypedNull{DataType::Text})}) {
        auto& row = native(*user_context);
        row.properties.emplace(String("_extension", r), Value(r, value));
        auto result = user_context->encode_entity_json(row, profiles[0]);
        check(!result, "Untyped extensions do not infer logical scalar kinds");
        error(result.error(), "WIRE_DYNAMIC_TYPE_REQUIRED", "/_extension");
    }
    auto& row = native(*user_context);
    row.properties.emplace(String("_count", r), Value(r, UINT64_MAX));
    auto unsafe = user_context->encode_entity_json(row, profiles[0]);
    check(!unsafe, "Large untyped integers never become apparently exact JSON numbers");
    error(unsafe.error(), "WIRE_UNTYPED_INTEGER_PRECISION", "/_count");
}

void relations() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    fixture::install(*user_context);
    const auto r = user_context->memory_resource();
    auto value = user_context->decode_entity_json<fixture::Probe>(
        R"({"id":"7","version":"1","rootRecord":{"id":"1","version":"2","displayName":"Loaded"}})",
        profiles[0]);
    check(value && value.value().row.get("root_record_id")->try_u64() == 1 &&
              value.value().state.resolve_relation_option<fixture::Root>(
                  "WireProbe", 7, "root_record"),
          "Forward detail hydration retains the real foreign key and loaded association");
    auto encoded = user_context->encode_entity_json(value.value(), profiles[0]);
    check(encoded && get(get(json(r, encoded.value()), "rootRecord"), "id") == Json(r, "1"),
          "Selected forward details serialize through the shared identity graph");
    auto reverse = user_context->decode_entity_json<fixture::Root>(
        R"({"id":"1","version":"2","probeList":[{"id":"7","version":"1","referenceCode":"Child"}]})",
        profiles[0]);
    check(reverse && reverse.value().state.resolve_relation_list<fixture::Probe>(
                         "WireRoot", 1, "probe_list"),
          "Reverse list hydration delegates to the common graph decoder");
    auto output = user_context->encode_entity_json(reverse.value(), profiles[0]);
    check(output &&
              std::get<Json::Array>(get(json(r, output.value()), "probeList").data).size() == 1,
          "Only selected relation members appear in the wire graph");
}

void null_relations() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    fixture::install(*user_context);
    const auto r = user_context->memory_resource();
    for (auto payload :
         {R"({"id":"1","singleProbe":null})", R"({"id":"1","probeList":[]})", R"({"id":"1"})"}) {
        auto value = user_context->decode_entity_json<fixture::Root>(payload, profiles[0]);
        check(bool(value),
              "Loaded-null inverse one, empty many and omitted relations decode independently");
        auto encoded = user_context->encode_entity_json(value.value(), profiles[0]);
        check(encoded && json(r, encoded.value()) == json(r, payload),
              "Inverse to-one does not invent a foreign-key cell or erase Loaded(null)");
    }
    auto forward = user_context->decode_entity_json<fixture::Probe>(
        R"({"id":"7","rootRecord":null})", profiles[0]);
    check(forward && forward.value().state.resolve_relation_option<fixture::Root>(
                         "WireProbe", 7, "root_record"),
          "Explicit null forward association retains its loaded edge marker");
    for (auto payload : {R"({"probeList":[]})", R"({"singleProbe":null})"}) {
        auto rejected = user_context->decode_entity_json<fixture::Root>(payload, profiles[0]);
        check(!rejected, "Graph presentation requires its owning entity identity");
        error(rejected.error(), "WIRE_ENTITY_ID_REQUIRED", "/id");
    }
    auto missing = user_context->decode_entity_json<fixture::Probe>(R"({"id":"7","rootRecord":{}})",
                                                                    profiles[0]);
    check(!missing, "A forward detail needs the target identity");
    error(missing.error(), "WIRE_REFERENCE_ID_REQUIRED", "/rootRecord");
}

void bounds() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& model = fixture::install(*user_context);
    const auto r = user_context->memory_resource();
    for (auto limits : {entity_json::Limits{0, 64, 100},
                        entity_json::Limits{100, 0, 100},
                        entity_json::Limits{100, 65, 100},
                        entity_json::Limits{100, 64, 0}}) {
        auto bad = model.with_limits(limits);
        check(!bad, "Invalid model limits reject instead of mutating the installed capability");
        error(bad.error(), "WIRE_MODEL", "");
    }
    constexpr std::string_view byte_payload = R"({"referenceCode":"value"})";
    constexpr std::string_view depth_payload = R"({"raw":{"a":[1]}})";
    constexpr std::string_view node_payload = R"({"count":1,"flag":true,"ratio":1})";
    for (auto [payload, limits] :
         {std::pair(byte_payload, entity_json::Limits{byte_payload.size(), 64, 100}),
          std::pair(depth_payload, entity_json::Limits{1024, 3, 100}),
          std::pair(node_payload, entity_json::Limits{1024, 64, 4})}) {
        auto accepted = model.with_limits(limits);
        check(accepted && accepted.value().decode_values(r, "WireProbe", payload, profiles[0]),
              "Each input resource limit accepts its exact boundary independently");
        if (payload == byte_payload) {
            --limits.max_bytes;
        } else if (payload == depth_payload) {
            --limits.max_depth;
        } else {
            --limits.max_nodes;
        }
        auto rejected = model.with_limits(limits);
        check(bool(rejected), "Positive resource limits form a valid model view");
        auto result = rejected.value().decode_values(r, "WireProbe", payload, profiles[0]);
        check(!result, "The first value beyond each independent input bound rejects");
        error(result.error(), "WIRE_JSON_LIMIT", "");
    }
    auto scalar = user_context->decode_entity_json<fixture::Probe>(R"({"count":1})", profiles[0]);
    check(bool(scalar), "The output bound fixture uses real typed hydration");
    auto exact_output = model.with_limits({11, 1, 2});
    check(exact_output && exact_output.value().serialize(r, scalar.value(), profiles[0]),
          "A scalar output accepts its exact byte, depth and node boundaries");
    for (auto limits : {entity_json::Limits{10, 64, 100}, entity_json::Limits{1024, 64, 1}}) {
        auto limited = model.with_limits(limits);
        auto result = limited.value().serialize(r, scalar.value(), profiles[0]);
        check(!result && result.error().code == "WIRE_JSON_LIMIT",
              "Output byte and node budgets reject without returning a partial document");
    }
    check(model.decode_values(r, "WireProbe", R"({"raw":{"a":[1]}})", profiles[0]).is_ok(),
          "A limited clone does not change the installed model's bounds");
    for (auto payload : {"", "{", "{} {}", "{\"id\":1,}", "[", "NaN"}) {
        auto result = model.decode_values(r, "WireProbe", payload, profiles[0]);
        check(!result, "Malformed JSON never reaches the Context decoder");
        error(result.error(), "WIRE_INVALID_JSON", "");
    }
    auto batch = model.decode_values(r, "WireProbe", "{}", profiles[0], true);
    check(!batch, "Batch input must be a JSON array");
    error(batch.error(), "WIRE_ENTITY_ARRAY_REQUIRED", "");
}

void schema_validation() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    const auto r = user_context->memory_resource();
    for (int mutation = 0; mutation < 12; ++mutation) {
        auto definitions = fixture::definitions(r);
        switch (mutation) {
        case 0:
            definitions[0].name = "  ";
            break;
        case 1:
            definitions.emplace_back(definitions[0]);
            break;
        case 2:
            definitions[0].fields[1].kind.type = Type::Id;
            break;
        case 3:
            definitions[0].fields[0].is_nullable = true;
            break;
        case 4:
            definitions[0].fields[2].canonical = "_forbidden";
            break;
        case 5:
            definitions[0].fields[2].record = "id";
            break;
        case 6:
            definitions[0].fields.emplace_back(
                "displayName", "extra", entity_json::Kind(r, Type::Text));
            break;
        case 7:
            definitions[1].fields.back().kind.detail_key = "version";
            break;
        case 8:
            definitions[1].fields.back().kind.target = "Absent";
            break;
        case 9:
            definitions[0].fields.back().is_nullable = true;
            break;
        case 10:
            definitions[0].fields[2].record.clear();
            break;
        case 11:
            definitions[1].fields.back().kind.detail_key.clear();
            break;
        }
        const auto before = user_context->allocation_stats().issued_objects;
        auto result = JsonModel::create(r, definitions);
        check(!result,
              "Invalid model vocabulary, identity roles, names and relation definitions reject");
        error(result.error(), "WIRE_MODEL", "");
        check(user_context->allocation_stats().issued_objects == before,
              "Invalid schema construction does not publish a managed schema dictionary");
    }
    auto empty = JsonModel::create(r, {});
    check(bool(empty), "The source permits an empty model without pretending it contains entities");
    auto unknown = empty.value().decode_values(r, "Absent", "{}", profiles[0]);
    check(!unknown, "Unknown modeled entities fail closed");
    error(unknown.error(), "WIRE_UNKNOWN_ENTITY", "");
}

void model_sharing() {
    GlobalContext global;
    const auto r = global.memory_resource();
    auto definitions = fixture::definitions(r);
    auto configured = JsonModel::create(r, definitions);
    check(bool(configured), "Create application-owned JSON definitions");
    auto& module = global.make<RuntimeModule>();
    module.entity<fixture::Root>().entity<fixture::Probe>().entity_json_model(configured.value());
    auto& copy = global.make<RuntimeModule>(module);
    auto first_user_context = module.into_context(global);
    auto second_user_context = copy.into_context(global);
    auto* first = first_user_context->get_resource<JsonModel>();
    auto* second = second_user_context->get_resource<JsonModel>();
    check(first && second && first != second &&
              &entity_json::detail::ModelAccess::schemas(*first) ==
                  &entity_json::detail::ModelAccess::schemas(*second),
          "Context wrappers share an immutable application schema, not mutable model options");
    const auto issued = first_user_context->allocation_stats().issued_objects;
    auto adjusted = first->with_limits({16, 64, 100000});
    check(adjusted && first_user_context->allocation_stats().issued_objects == issued &&
              &entity_json::detail::ModelAccess::schemas(adjusted.value()) ==
                  &entity_json::detail::ModelAccess::schemas(*first),
          "Changing local bounds does not allocate another schema dictionary");
    *first = adjusted.value();
    constexpr auto payload = R"({"id":"1","displayName":"A selected value"})";
    auto limited = first_user_context->decode_entity_json<fixture::Root>(payload, profiles[0]);
    auto ordinary = second_user_context->decode_entity_json<fixture::Root>(payload, profiles[0]);
    check(!limited && limited.error().code == "WIRE_JSON_LIMIT" && ordinary,
          "Per-Context model options do not mutate another Context's installed capability");
}

void retention() {
    GlobalContext global;
    const auto r = global.memory_resource();
    JsonModel* retained = nullptr;
    std::optional<JsonModel> borrow;
    JsonError* retained_error = nullptr;
    {
        auto user_context = global.make_user_context();
        auto& model = fixture::install(*user_context);
        borrow.emplace(model);
        retained = &global.make<JsonModel>(model);
        auto rejected =
            model.decode_values(user_context->memory_resource(),
                                "WireRoot",
                                R"({"id":"1","probeList":[{"count":"PRIVATE-CANARY"}]})",
                                profiles[0]);
        check(!rejected, "Retain a nested structured error through an explicit destination copy");
        retained_error = &global.make<JsonError>(rejected.error());
    }
    bool closed = false;
    try {
        (void)borrow->with_limits({32, 2, 20});
    } catch (const ReferenceError&) {
        closed = true;
    }
    check(closed, "Ordinary model wrappers do not keep a destroyed UserContext alive");
    auto decoded = retained->decode_values(
        r, "WireProbe", R"({"longValue":"9223372036854775807"})", profiles[0]);
    check(decoded && get(decoded.value(), "long_value") == Json(r, INT64_MAX),
          "Explicit Global retention deep-copies usable field dictionaries and logical kinds");
    error(*retained_error, "WIRE_INVALID_TYPE", "/probeList/0/count");
    check(retained_error->location.model_path(r) == "probe_list[0].count" &&
              retained_error->expected_kind ==
                  std::optional<String>(std::in_place, "signed 32-bit Integer", r),
          "Error retention keeps canonical locations and expected types after source destruction");
}

void carrier_and_cycles() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& model = fixture::install(*user_context);
    const auto r = user_context->memory_resource();
    auto& value = native(*user_context);
    value.missing_carrier = true;
    EntityJsonTraversal legacy(std::allocator_arg, Allocator(r));
    check(value.borrowed_json(r, legacy).has_value(),
          "The legacy-only fixture has valid presentation JSON");
    auto unsupported = user_context->encode_entity_json(value, profiles[0]);
    check(!unsupported, "Strict wire never falls back to a legacy presentation carrier");
    error(unsupported.error(), "WIRE_ENTITY_CARRIER_REQUIRED", "");
    Record root_values(r);
    root_values.emplace(String("id", r), Value(r, std::uint64_t(1)));
    auto& root = user_context->make<fixture::Root>(
        CompactRow(std::allocator_arg, Allocator(r), root_values));
    auto& probe = native(*user_context);
    probe.row.insert(String("root_record_id", r), Value(r, std::uint64_t(1)));
    root.embedded_probe = &probe;
    probe.embedded_root = &root;
    auto cycle = user_context->encode_entity_json(root, profiles[0]);
    check(!cycle, "Strict graph traversal rejects actual selected object cycles");
    error(cycle.error(), "WIRE_ENTITY_CYCLE", "");
    auto shallow = model.with_limits({1024, 1, 100});
    auto limit = shallow.value().serialize(r, root, profiles[0]);
    check(!limit, "Strict traversal never silently truncates an over-depth graph");
    error(limit.error(), "WIRE_JSON_LIMIT", "");
}

void model_missing() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& value = native(*user_context);
    auto encoded = user_context->encode_entity_json(value, profiles[0]);
    auto decoded = user_context->decode_entity_json<fixture::Probe>("not JSON", profiles[0]);
    check(!encoded && !decoded, "Missing trusted model capability is an explicit error");
    error(encoded.error(), "WIRE_MODEL_NOT_INSTALLED", "");
    error(decoded.error(), "WIRE_MODEL_NOT_INSTALLED", "");
}

void references_mismatch() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& model = fixture::install(*user_context);
    const auto r = user_context->memory_resource();
    Record detail(r);
    detail.emplace(String("id", r), Value(r, std::uint64_t(2)));
    Record record(r);
    record.emplace(String("root_record_id", r), Value(r, std::uint64_t(1)));
    record.emplace(String("root_record", r), Value(r, detail));
    auto mismatch = model.encode_values(r, "WireProbe", record, profiles[0]);
    check(!mismatch, "Selected detail IDs cannot contradict the real FK storage cell");
    error(mismatch.error(), "WIRE_REFERENCE_ID_MISMATCH", "/rootRecord");
    record.insert_or_assign(String("root_record", r), Value(r));
    auto filtered = model.encode_values(r, "WireProbe", record, profiles[0]);
    check(filtered && get(json(r, filtered.value()), "rootRecord") == Json(r, "1"),
          "A filtered/null detail does not erase a persisted non-null association identity");
}

#if defined(__unix__)
void reentrant_close() {
    const auto child = fork();
    check(child >= 0, "Create an owned callback-lifetime probe");
    if (child == 0) {
        std::set_terminate([] {
            _exit(86);
        });
        GlobalContext global;
        auto user_context = global.make_user_context();
        fixture::install(*user_context);
        auto& value = native(*user_context);
        value.close_during_read = true;
        value.closing_context = user_context.get();
        (void)user_context->encode_entity_json(value, profiles[0]);
        _exit(1);
    }
    int status = 0;
    check(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 86,
          "Borrowed carrier callbacks cannot destroy their active Context");
}
#endif

void probe() {
    GlobalContext global;
    auto input_user_context = global.make_user_context();
    String line(input_user_context->memory_resource());
    while (std::getline(std::cin, line)) {
        auto user_context = global.make_user_context();
        auto& model = fixture::install(*user_context);
        const auto r = user_context->memory_resource();
        auto envelope = json(r, line);
        const auto* payload = std::get_if<String>(&get(envelope, "payload").data);
        const auto* profile_name = std::get_if<String>(&get(envelope, "profile").data);
        const auto* entity = std::get_if<String>(&get(envelope, "entity").data);
        check(payload && profile_name && entity, "Invalid model JSON probe envelope");
        auto profile = *profile_name == "camel"   ? profiles[0]
                       : *profile_name == "snake" ? profiles[1]
                                                  : profiles[2];
        check(*profile_name == "camel" || *profile_name == "snake" || *profile_name == "pascal",
              "Invalid probe profile");
        Result<String, JsonError> result = [&] {
            if (*entity == "WireProbe") {
                auto value = model.deserialize<fixture::Probe>(*user_context, *payload, profile);
                if (!value) {
                    return Result<String, JsonError>::err(r, std::move(value).error());
                }
                return model.serialize(r, value.value(), profile);
            }
            check(*entity == "WireRoot", "Invalid probe entity");
            auto value = model.deserialize<fixture::Root>(*user_context, *payload, profile);
            if (!value) {
                return Result<String, JsonError>::err(r, std::move(value).error());
            }
            return model.serialize(r, value.value(), profile);
        }();
        Json::Object output(r);
        output.emplace("ok", Json(r, bool(result)));
        output.emplace(result ? "value" : "error",
                       result ? json(r, result.value()) : result.error().to_wire(r));
        std::cout << Json(r, output).dump(r) << '\n';
    }
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        check(argc == 2, "Specify one model-owned JSON contract");
        const auto contract = std::string_view(argv[1]);
        if (contract == "scalar_round_trip") {
            scalar_round_trip();
        } else if (contract == "sparse_batch") {
            sparse_batch();
        } else if (contract == "duplicate_keys") {
            duplicate_keys();
        } else if (contract == "wrong_names") {
            wrong_names();
        } else if (contract == "invalid_scalars") {
            invalid_scalars();
        } else if (contract == "temporal") {
            temporal();
        } else if (contract == "aliases") {
            aliases();
        } else if (contract == "alias_collisions") {
            alias_collisions();
        } else if (contract == "nonfinite_dynamic") {
            nonfinite_and_dynamic();
        } else if (contract == "relations") {
            relations();
        } else if (contract == "null_relations") {
            null_relations();
        } else if (contract == "bounds") {
            bounds();
        } else if (contract == "schema_validation") {
            schema_validation();
        } else if (contract == "model_sharing") {
            model_sharing();
        } else if (contract == "retention") {
            retention();
        } else if (contract == "carrier_cycles") {
            carrier_and_cycles();
        } else if (contract == "model_missing") {
            model_missing();
        } else if (contract == "reference_mismatch") {
            references_mismatch();
        }
#if defined(__unix__)
        else if (contract == "reentrant_close") {
            reentrant_close();
        }
#endif
        else if (contract == "probe") {
            probe();
            return 0;
        } else {
            throw std::invalid_argument("Unknown model-owned JSON contract");
        }
        std::cout << "Rust 8.2.0 model-owned JSON contract passed: " << contract << '\n';
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
