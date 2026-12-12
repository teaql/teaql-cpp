#include "order_item.hpp"
#include "../../tests/support/model_json_8_2_0_fixture.hpp"
#include <iostream>

namespace {
using namespace teaql;
namespace ref = object_reference;
using object_reference_test::OrderItem;
constexpr const char* key = "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8=";
constexpr std::string_view vector =
    "tsr1.8PHy8_T19vf4-fr76QZDAHw60nTgCAhlcbWdSWjcDqGnUXUWqz3eO19VtUE";

void check(bool ok, std::string_view message) {
    if (!ok) {
        throw std::runtime_error(std::string(message));
    }
}

template <class F>
void failure(F&& operation, std::string_view code) {
    try {
        operation();
    } catch (const ObjectReferenceError& error) {
        check(error.what() == code, "unexpected failure");
        return;
    }
    throw std::runtime_error("expected a codec failure");
}

template <class T>
T take(Result<T, entity_json::Error> result) {
    if (!result) {
        throw std::runtime_error(std::string(result.error().code) + " at " +
                                 std::string(result.error().instance_path));
    }
    return std::move(result).value();
}

template <class T>
void rejected(Result<T, entity_json::Error> result,
              std::string_view code,
              std::string_view path = "") {
    check(!result && result.error().code == code && result.error().instance_path == path, code);
}

struct Extended final : ObjectReferenceIdentity {
    std::int64_t id() const override {
        return 8;
    }

    std::int64_t version() const override {
        return 9;
    }

    std::string_view extra = "extension";
};

class Custom final : public ObjectReferenceCodec {
public:
    mutable const UserContext* last = nullptr;
    mutable const ObjectReferenceIdentity* input = nullptr;
    mutable int issues = 0, restores = 0;

    String protect(const UserContext& user_context,
                   std::string_view,
                   const ObjectReferenceIdentity& identity) const override {
        last = &user_context;
        input = &identity;
        ++issues;
        return String(" custom:opaque! ", user_context.memory_resource());
    }

    const ObjectReferenceIdentity& restore(const UserContext& user_context,
                                           std::string_view token,
                                           std::string_view) const override {
        last = &user_context;
        ++restores;
        if (token != " custom:opaque! ") {
            throw ObjectReferenceError(ObjectReferenceFailure::Invalid);
        }
        return user_context.make_resource<Extended>();
    }
};

void codec() {
    unsetenv("TEAQL_SECURE_DOC_REF_KEY");
    GlobalContext disabled;
    ref::Configuration(disabled).install();
    UserContext disabled_user_context(disabled);
    object_reference_test::install(disabled_user_context);
    rejected(ref::read<OrderItem>(disabled_user_context,
                                  "{}",
                                  [](auto, auto) {
                                      return ref::InputMode::CreateOnly;
                                  }),
             "REFERENCE_UNAVAILABLE");
    rejected(ref::write_many<OrderItem>(disabled_user_context, {}), "REFERENCE_UNAVAILABLE");
    for (auto invalid : {"",
                         "password",
                         "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh9=",
                         "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8=\n"}) {
        setenv("TEAQL_SECURE_DOC_REF_KEY", invalid, 1);
        failure(
            [] {
                GlobalContext g;
                ref::Configuration(g).enable_default().install();
            },
            "REFERENCE_CONFIGURATION");
    }
    setenv("TEAQL_SECURE_DOC_REF_KEY", key, 1);
    GlobalContext global;
    ref::Configuration(global).enable_default().install();
    UserContext user_context(global);
    object_reference_test::install(user_context);
    auto typed = take(user_context.decode_entity_json<OrderItem>(
        R"({"id":"17","version":"4","quantity":2})", JsonFieldNamingProfile::CamelCase));
    auto issued =
        Json::parse(user_context.memory_resource(), take(ref::write(user_context, typed)));
    const auto& token =
        std::get<String>(std::get<Json::Object>(issued->data).at("_secureDocRef").data);
    check(user_context.restore_object_reference(token, "order_item").id() == 17,
          "exact original KSML type");
    failure(
        [&] {
            (void)user_context.restore_object_reference(token, "OrderItem");
        },
        "REFERENCE_INVALID");
    const auto& identity = user_context.restore_object_reference(vector, "order_item");
    check(identity.id() == INT64_MIN && identity.version() == INT64_MAX, "portable signed vector");
    ref::Identity pair(-17, INT64_MIN);
    const auto one = user_context.protect_object_reference("入学申请", pair),
               two = user_context.protect_object_reference("入学申请", pair);
    check(one.size() == 64 && one != two, "random nonce");
    UserContext second_user_context(global);
    check(second_user_context.restore_object_reference(one, "入学申请").version() == INT64_MIN,
          "request independent restore");
    failure(
        [&] {
            (void)second_user_context.restore_object_reference(one, "Other");
        },
        "REFERENCE_INVALID");
    for (std::size_t index : {5u, 26u, 62u}) {
        auto changed = String(one, user_context.memory_resource());
        changed[index] = changed[index] == 'A' ? 'B' : 'A';
        failure(
            [&] {
                (void)user_context.restore_object_reference(changed, "入学申请");
            },
            "REFERENCE_INVALID");
    }
    for (auto invalid : {std::string(vector) + "=",
                         std::string(vector.substr(1)),
                         "tqr1." + std::string(vector.substr(5)),
                         std::string(vector.substr(0, 63)) + "F"}) {
        failure(
            [&] {
                (void)user_context.restore_object_reference(invalid, "order_item");
            },
            "REFERENCE_INVALID");
    }
    setenv("TEAQL_SECURE_DOC_REF_KEY", "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=", 1);
    GlobalContext rotated;
    ref::Configuration(rotated).enable_default().install();
    UserContext rotated_user_context(rotated);
    failure(
        [&] {
            (void)rotated_user_context.restore_object_reference(one, "入学申请");
        },
        "REFERENCE_INVALID");
    check(user_context.restore_object_reference(one, "入学申请").id() == -17, "key loaded once");
}

void mappings() {
    unsetenv("TEAQL_SECURE_DOC_REF_KEY");
    GlobalContext global;
    ref::Configuration(global).enable_default().with_codec<Custom>().install();
    UserContext user_context(global);
    object_reference_test::install(user_context);
    const auto& codec = dynamic_cast<const Custom&>(user_context.object_reference_codec());
    Extended extended;
    auto custom_ref = user_context.protect_object_reference("OrderItem", extended);
    check(codec.input == &extended, "custom input interface");
    auto& result = dynamic_cast<const Extended&>(
        user_context.restore_object_reference(custom_ref, "OrderItem"));
    check(result.extra == "extension" && codec.last == &user_context, "custom restore interface");
    auto row = take(user_context.decode_entity_json<OrderItem>(
        R"({"id":"8","version":"9","quantity":3})", JsonFieldNamingProfile::CamelCase));
    check(take(ref::write(user_context, row)) ==
              R"({"_secureDocRef":" custom:opaque! ","quantity":3})",
          "typed writer");
    auto changed = take(
        ref::read<OrderItem>(user_context, R"({"_secureDocRef":" custom:opaque! ","quantity":5})"));
    check(take(user_context.encode_entity_json(changed, JsonFieldNamingProfile::CamelCase)) ==
              R"({"id":"8","quantity":5,"version":"9"})",
          "typed hydration");
    auto items = take(ref::read_many<OrderItem>(
        user_context,
        R"([{"_secureDocRef":" custom:opaque! "},{"_secureDocRef":" custom:opaque! "}])"));
    check(items.size() == 2 &&
              take(ref::write_many<OrderItem>(user_context, items)) ==
                  R"([{"_secureDocRef":" custom:opaque! "},{"_secureDocRef":" custom:opaque! "}])",
          "typed list");
    auto member =
        ObjectLocation::root(user_context.memory_resource()).member("request/body").member("items");
    rejected(ref::read_many_at<OrderItem>(user_context, "[{}]", member),
             "REFERENCE_REQUIRED",
             "/request~1body/items/0");
    auto created = take(ref::read_at<OrderItem>(user_context,
                                                R"({"quantity":1})",
                                                member,
                                                [](std::string_view type, std::string_view path) {
                                                    return type == "order_item" &&
                                                                   path == "/request~1body/items"
                                                               ? ref::InputMode::CreateOnly
                                                               : ref::InputMode::ExistingOnly;
                                                }));
    check(!created.is_field_loaded("version"), "DTO member policy absolute path");
    auto before = codec.restores;
    for (std::string_view raw :
         {R"({"id":null})", R"({"version":0,"_secureDocRef":"x"})", R"({"Id":8})"}) {
        rejected(ref::read<OrderItem>(user_context, raw), "REFERENCE_RAW_IDENTITY");
    }
    rejected(ref::read<OrderItem>(user_context, R"({"_secureDocRef":"x","_secureDocRef":"x"})"),
             "REFERENCE_DUPLICATE_MEMBER",
             "/_secureDocRef");
    rejected(ref::read<OrderItem>(user_context, R"({"Id":"1","id":"1"})"),
             "REFERENCE_DUPLICATE_MEMBER",
             "/id");
    rejected(ref::read<OrderItem>(user_context, R"({"_secureDocRef":null})"),
             "REFERENCE_INVALID",
             "/_secureDocRef");
    rejected(ref::read<OrderItem>(user_context, "{}"), "REFERENCE_REQUIRED");
    rejected(ref::read<OrderItem>(user_context,
                                  R"({"_secureDocRef":"x"})",
                                  [](auto, auto) {
                                      return ref::InputMode::CreateOnly;
                                  }),
             "REFERENCE_INPUT_MODE");
    check(codec.restores == before, "identity validation before restore");
    auto fresh = take(ref::read<OrderItem>(user_context, R"({"quantity":1})", [](auto, auto) {
        return ref::InputMode::CreateOrExisting;
    }));
    check(!fresh.is_field_loaded("id") && fresh.row.get("quantity")->try_i64() == 1, "creation");
    before = codec.issues;
    row.state.mark_as_new(EntityKey::for_type<OrderItem>(user_context.memory_resource(), 8u));
    check(take(ref::write(user_context, row)) == R"({"quantity":3})" && codec.issues == before,
          "new preallocated identity");
    for (auto json :
         {R"({"id":"8","quantity":7})", R"({"version":"9","quantity":7})", R"({"quantity":7})"}) {
        auto partial = take(
            user_context.decode_entity_json<OrderItem>(json, JsonFieldNamingProfile::CamelCase));
        check(take(ref::write(user_context, partial)) == R"({"quantity":7})" &&
                  codec.issues == before,
              "incomplete identity");
    }
    GlobalContext another;
    auto& existing = another.make_resource<Custom>();
    ref::Configuration(another).with_codec(existing).enable_default().install();
    UserContext separate_user_context(another);
    check(&separate_user_context.object_reference_codec() == &existing && &existing != &codec,
          "explicit instance; independent runtimes");
    UserContext next_user_context(global);
    check(&next_user_context.object_reference_codec() == &codec, "shared runtime codec");
    (void)next_user_context.restore_object_reference(custom_ref, "OrderItem");
    check(codec.last == &next_user_context, "current request user_context");
}

void graph() {
    using namespace model_json_fixture;
    GlobalContext global;
    ref::Configuration(global).with_codec<Custom>().install();
    UserContext user_context(global);
    auto r = user_context.memory_resource();
    auto& module = user_context.make<RuntimeModule>();
    module.entity<Root>().entity<Probe>();
    auto models = model_json_fixture::definitions(r);
    models[0].ksml_type = "wire_root";
    models[1].ksml_type = "wire_probe";
    auto model = entity_json::Model::create(r, models);
    module.entity_json_model(model.value()).apply_to(user_context);
    auto profile = JsonFieldNamingProfile::CamelCase;
    auto probe = take(user_context.decode_entity_json<Probe>(
        R"({"id":"8","version":"9","raw":{"id":1,"_secureDocRef":"ordinary"},"rootRecord":"12"})",
        profile));
    auto output = take(ref::write(user_context, probe));
    check(output.find(R"("rootRecord":{})") != output.npos &&
              output.find(R"("raw":{"_secureDocRef":"ordinary","id":1})") != output.npos,
          "raw FK representation; untyped JSON untouched");
    auto& codec = dynamic_cast<const Custom&>(user_context.object_reference_codec());
    auto before = codec.restores;
    rejected(ref::read<Root>(user_context,
                             R"({"_secureDocRef":" custom:opaque! ","probeList":[{"id":"4"}]})"),
             "REFERENCE_RAW_IDENTITY",
             "/probeList/0");
    check(codec.restores == before + 1, "nested validation");
    rejected(
        ref::read<Probe>(user_context, R"({"_secureDocRef":" custom:opaque! ","rootRecord":"8"})"),
        "REFERENCE_RAW_IDENTITY",
        "/rootRecord");
    auto root = take(user_context.decode_entity_json<Root>(
        R"({"id":"100","version":"1","singleProbe":{"id":"8","version":"9","count":1},"probeList":[]})",
        profile));
    auto nested = take(ref::write(user_context, root));
    check(nested.find(R"("singleProbe":{"_secureDocRef":" custom:opaque! ","count":1})") !=
                  nested.npos &&
              nested.find(R"("probeList":[])") != nested.npos,
          "nested entity; loaded empty list");
    probe.properties.emplace("_secureDocRef", Value(user_context.memory_resource(), "collision"));
    rejected(ref::write(user_context, probe), "REFERENCE_FIELD_COLLISION");
}
}

void generated_model_test();

int main() {
    try {
        codec();
        mappings();
        graph();
        generated_model_test();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
