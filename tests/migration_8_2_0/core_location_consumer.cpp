#include <concepts>
#include <iostream>
#include <memory_resource>
#include <map>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <variant>
#if defined(TEAQL_LOCATION_MODULE)
import teaql_core;
#else
#include <teaql/core.hpp>
#include <teaql/memory/arena.hpp>
#endif

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}
}

int main() {
    using namespace teaql;
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    Arena source(4096, std::pmr::new_delete_resource());
    Arena destination(4096, std::pmr::new_delete_resource());
    ObjectLocation* retained = nullptr;
    {
        auto& location = source.make<ObjectLocation>();
        location.member("school_type").element(2).member("a~/b.c");
        check(location.level() == 3 && !location.is_root(), "Canonical segment count is preserved");
        check(location.model_path(&source) == "school_type[2].a~/b.c",
              "Literal punctuation is canonical data, not a parsed display path");
        check(location.native_path(&source) == location.model_path(&source),
              "The existing native-path contract remains unchanged");
        for (auto [profile, expected] :
             {std::pair{JsonFieldNamingProfile::CamelCase, "/schoolType/2/a~0~1b.c"},
              {JsonFieldNamingProfile::SnakeCase, "/school_type/2/a~0~1b.c"},
              {JsonFieldNamingProfile::PascalCase, "/SchoolType/2/A~0~1b.c"}}) {
            check(location.instance_path_with(&source, profile) == expected,
                  "Profiles and JSON pointer escaping preserve their qualified behavior");
        }
        check(json_field_name(&source, "ß_key", JsonFieldNamingProfile::PascalCase) == "SSKey",
              "Existing Unicode uppercase expansion remains available in Core");
        for (auto name : {"", "camelCase", "snake_case", "PascalCase"}) {
            check(bool(json_field_naming_from_model_value(&source, name)),
                  "Every supported profile is accepted");
        }
        for (auto name : {"CAMEL_CASE", " snake_case", "unknown"}) {
            check(!json_field_naming_from_model_value(&source, name),
                  "Invalid naming profiles retain explicit refusal");
        }
        auto& wire = source.make<WireLocationSegment>(std::string_view("a~/b.c"));
        auto json = wire.to_json(&source);
        const auto& fields = std::get<Json::Object>(json.data);
        check(std::get<String>(fields.find("kind")->second.data) == "property" &&
                  std::get<String>(fields.find("name")->second.data) == "a~/b.c",
              "The wire property retains canonical identity");
        retained = &destination.make<ObjectLocation>(location);
        check(std::same_as<core::ObjectLocation, ObjectLocation>,
              "Core namespace aliases retain the same declaration");
    }
    source.close();
    check(retained->instance_path_with(&destination, JsonFieldNamingProfile::SnakeCase) ==
              "/school_type/2/a~0~1b.c",
          "An explicit destination copy survives source destruction");
    std::cout << "Core-only location ownership, wire naming and explicit copies passed\n";
}
