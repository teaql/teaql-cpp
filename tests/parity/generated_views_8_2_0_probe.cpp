#include <cpp_native_metadata.hpp>
#include <iostream>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

constexpr std::array<std::string_view, 16> hints{"missing",
                                                 "null",
                                                 "School",
                                                 "Academy",
                                                 "ResearchAcademy",
                                                 "Platform",
                                                 "Unknown",
                                                 "school",
                                                 "",
                                                 "integer",
                                                 "unsigned",
                                                 "boolean",
                                                 "typed_null",
                                                 "json_string",
                                                 "json_null",
                                                 "invalid_hint_bad_scalar"};

CompactRow row(Memory memory, std::string_view hint) {
    Record fields(memory);
    fields.emplace(String("id", memory), Value(memory, std::uint64_t(7)));
    fields.emplace(String("version", memory), Value(memory, std::int64_t(1)));
    fields.emplace(String("name", memory), Value(memory, "Readonly view"));
    fields.emplace(String("rank", memory), Value(memory, std::int64_t(3)));
    if (hint != "missing") {
        Value value(memory);
        if (hint == "integer") {
            value = Value(memory, std::int64_t(9));
        } else if (hint == "unsigned") {
            value = Value(memory, std::uint64_t(9));
        } else if (hint == "boolean") {
            value = Value(memory, false);
        } else if (hint == "typed_null") {
            value = Value(memory, TypedNull{DataType::Text});
        } else if (hint == "json_string") {
            value = Value(memory, Json(memory, "Academy"));
        } else if (hint == "json_null") {
            value = Value(memory, Json(memory));
        } else if (hint == "invalid_hint_bad_scalar") {
            value = Value(memory, "Unknown");
        } else if (hint != "null") {
            value = Value(memory, hint);
        }
        fields.emplace(String("_type_", memory), std::move(value));
    }
    if (hint == "invalid_hint_bad_scalar") {
        fields.insert_or_assign(String("rank", memory), Value(memory, "Invalid modeled Integer"));
    }
    return CompactRow(std::allocator_arg, Allocator(memory), std::move(fields));
}

template <class Model>
void observe(UserContext& user_context, Json::Array& observations, std::string_view prefix) {
    auto memory = user_context.memory_resource();
    for (auto hint : hints) {
        String id(prefix, memory);
        id += '/';
        id += hint;
        Json::Object observed(memory);
        observed.emplace("id", Json(memory, id));
        auto decoded = Model::from_compact_row(memory, row(memory, hint));
        observed.emplace("ok", Json(memory, bool(decoded)));
        if (!decoded) {
            observed.emplace("entity", Json(memory, decoded.error().entity));
            observed.emplace("message", Json(memory, decoded.error().message));
        } else {
            auto& entity = decoded.value();
            observed.emplace("static_type", Json(memory, Model::ENTITY_NAME));
            observed.emplace("runtime_type", Json(memory, entity.runtime_type()));
            Model clone(std::allocator_arg, Allocator(memory), entity);
            observed.emplace("clone_runtime_type", Json(memory, clone.runtime_type()));
            observed.emplace("type_property",
                             Json(memory, entity.dynamic_property("_type_") != nullptr));
            observed.emplace("type_present", Json(memory, entity.has_dynamic_property("_type_")));
            Model carrier(std::allocator_arg, Allocator(memory), entity);
            observed.emplace("mutation_has_type",
                             Json(memory, std::move(carrier).into_values().contains_key("_type_")));
            Model presentation(std::allocator_arg, Allocator(memory), entity);
            auto json = std::move(presentation).into_json(memory);
            auto& fields = std::get<Json::Object>(json.data);
            auto type = fields.find("_type_");
            observed.emplace("json_type",
                             type == fields.end() ? Json(memory)
                                                  : detail::clone_in(memory, type->second));
            auto other = School::from_compact_row(memory, row(memory, "Academy"));
            entity.on_loaded(AnyRef(other.value().root));
            observed.emplace("shared_graph_runtime_type", Json(memory, entity.runtime_type()));
        }
        observations.emplace_back(Json(memory, std::move(observed)));
    }
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    {
        auto memory = user_context->memory_resource();
        Json::Array observations(memory);
        observe<School>(*user_context, observations, "school");
        observe<Academy>(*user_context, observations, "academy");
        observe<ResearchAcademy>(*user_context, observations, "research_academy");
        observe<Platform>(*user_context, observations, "platform");
        std::cout << Json(memory, std::move(observations)).dump(memory) << '\n';
    }
}
