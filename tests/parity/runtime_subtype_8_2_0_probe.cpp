#include "../support/runtime_subtype_8_2_0_fixture.hpp"
#include <teaql/core/detail/model_json.hpp>
#include "fixture_value.hpp"
#include <iostream>

namespace {
using namespace runtime_subtype_fixture;

Value hint(Memory resource, std::string_view kind) {
    if (kind == "null" || kind == "missing") {
        return Value(resource);
    }
    if (kind == "integer") {
        return Value(resource, std::int64_t(9));
    }
    if (kind == "unsigned") {
        return Value(resource, std::uint64_t(9));
    }
    if (kind == "boolean") {
        return Value(resource, true);
    }
    if (kind == "typed_null") {
        auto value = Value(resource);
        value.data = TypedNull{DataType::Text};
        return value;
    }
    if (kind == "json") {
        return Value(resource, Json(resource, "Academy"));
    }
    return Value(resource, kind);
}

template <bool Runtime>
Json observe(Memory resource, const Json& input) {
    const auto kind = text(field(input, "hint"));
    const auto action = text(field(input, "action"));
    auto value = hint(resource, kind);
    auto decoded = View<Runtime>::from_compact_row(
        resource, row(resource, kind == "missing" ? nullptr : &value));
    auto out = detail::model_json(resource);
    detail::model_put(out, "ok", bool(decoded));
    if (!decoded) {
        detail::model_put(out, "entity", decoded.error().entity);
        detail::model_put(out, "message", decoded.error().message);
        return out;
    }
    auto entity = action == "clone" ? detail::clone_in(resource, decoded.value())
                                    : std::move(decoded).value();
    if constexpr (Runtime) {
        auto other = View<true>::from_compact_row(resource, row(resource));
        other.value().runtime->set_loaded_runtime_type(*identities()[2]);
        if (action == "shared") {
            entity.on_loaded(AnyRef(*other.value().runtime));
        } else if (action == "loaded") {
            *entity.runtime = entity.runtime->with_loaded_view_from(*other.value().runtime);
        } else if (action == "fresh") {
            *entity.runtime =
                EntityRuntimeState::fresh_with_shared_graph(resource, *entity.runtime);
        }
        detail::model_put(out, "changes", entity.runtime->current_change_set().changes().size());
        detail::model_put(
            out, "other_view", entity.runtime->loaded_runtime_type("Other").has_value());
    } else {
        detail::model_put(out, "changes", Json(resource));
        detail::model_put(out, "other_view", Json(resource));
    }
    detail::model_put(out, "static_type", View<Runtime>::ENTITY_NAME);
    detail::model_put(out, "runtime_type", entity.runtimeType());
    detail::model_put(out, "root", *entity.row.get("root")->try_text());
    auto json = std::move(detail::clone_in(resource, entity)).into_json(resource);
    auto& fields = std::get<Json::Object>(json.data);
    const auto found = fields.find("_type_");
    detail::model_put(
        out, "json_type", found == fields.end() ? Json(resource) : Json(resource, found->second));
    auto values = std::move(entity).into_values();
    detail::model_put(out, "mutation_has_type", values.fields.contains("_type_"));
    return out;
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext global;
        std::string line;
        while (std::getline(std::cin, line)) {
            auto user_context = global.make_user_context();
            auto resource = user_context->memory_resource();
            auto input = Json::parse(resource, line);
            if (!input) {
                return 2;
            }
            const auto runtime = text(field(input.value(), "carrier")) == "runtime";
            auto output = runtime ? observe<true>(resource, input.value())
                                  : observe<false>(resource, input.value());
            std::cout << output.dump(resource) << '\n';
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
