#include <map>
#include <memory_resource>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
import teaql_runtime;

static_assert(std::is_same_v<teaql::entity_json::Model, teaql::runtime::entity_json::Model>);
static_assert(std::is_same_v<teaql::entity_json::Field, teaql::runtime::entity_json::Field>);

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    teaql::GlobalContext global;
    auto user_context = global.make_user_context();
    const auto memory = user_context->memory_resource();
    using namespace teaql::runtime::entity_json;
    teaql::Vector<Field> fields(memory);
    fields.emplace_back("id", "id", Kind(memory, Kind::Type::Id));
    fields.emplace_back("version", "version", Kind(memory, Kind::Type::Version));
    fields.emplace_back("display_name", "display_name", Kind(memory, Kind::Type::Text));
    teaql::Vector<Definition> definitions(memory);
    definitions.emplace_back("ModuleRow", fields);
    auto model = Model::create(memory, definitions);
    if (!model) {
        return 1;
    }
    teaql::Record values(memory);
    values.emplace(teaql::String("display_name", memory), teaql::Value(memory, "Module"));
    auto encoded = model.value().encode_values(
        memory, "ModuleRow", values, teaql::JsonFieldNamingProfile::CamelCase);
    if (!encoded || encoded.value() != R"({"displayName":"Module"})") {
        return 1;
    }
    auto decoded = model.value().decode_values(
        memory, "ModuleRow", encoded.value(), teaql::JsonFieldNamingProfile::CamelCase);
    if (!decoded || !std::get<teaql::Json::Object>(decoded.value().data).contains("display_name")) {
        return 1;
    }
    return teaql::runtime::json_field_name(
               memory, "display_name", teaql::JsonFieldNamingProfile::PascalCase) == "DisplayName"
               ? 0
               : 1;
}
