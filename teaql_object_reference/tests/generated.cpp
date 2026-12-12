#include <teaql/object_reference/json.hpp>
#include <cpp_graph_save/runtime.hpp>

void generated_model_test() {
    using namespace teaql;
    namespace ref = object_reference;
    // The committed generator product has pre-existing C++ runtime lookup names.
    // Supply the original names from its source model as binding metadata.
    setenv("TEAQL_SECURE_DOC_REF_KEY", "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8=", 1);
    GlobalContext global;
    ref::Configuration(global).enable_default().install();
    UserContext user_context(global);
    const std::array<ref::TypeName, 3> names{
        {{"Tenant", "tenant"}, {"Document", "document"}, {"Entry", "entry"}}};
    auto r = user_context.memory_resource();
    auto& generated = cpp_graph_save::generatedEntityJsonModel(user_context);
    auto mapped = ref::with_ksml_types(r, generated, names);
    auto& module = user_context.make<RuntimeModule>();
    module.entity<cpp_graph_save::Tenant>()
        .entity<cpp_graph_save::Document>()
        .entity<cpp_graph_save::Entry>();
    module.entity_json_model(mapped.value()).apply_to(user_context);
    constexpr auto profile = JsonFieldNamingProfile::CamelCase;
    auto row = user_context.decode_entity_json<cpp_graph_save::Tenant>(
        R"({"id":"101","version":"2","name":"Blue"})", profile);
    if (!row) {
        throw std::runtime_error("generated source hydration failed");
    }
    auto protected_value = ref::write(user_context, row.value(), profile);
    if (!protected_value) {
        throw std::runtime_error(std::string(protected_value.error().code));
    }
    auto json = Json::parse(r, protected_value.value());
    const auto& object = std::get<Json::Object>(json->data);
    const auto& token = std::get<String>(object.at("_secureDocRef").data);
    if (object.contains("id") || object.contains("version") ||
        user_context.restore_object_reference(token, "tenant").id() != 101) {
        throw std::runtime_error("generated source identity mapping failed");
    }
    auto restored = ref::read<cpp_graph_save::Tenant>(user_context, protected_value.value());
    if (!restored || restored.value().id() != 101 || restored.value().version() != 2 ||
        restored.value().name() != "Blue") {
        throw std::runtime_error("generated typed object did not round trip");
    }
}
