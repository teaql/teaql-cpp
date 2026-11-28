#pragma once
#include <teaql/runtime.hpp>
#include <algorithm>
#include <stdexcept>
#include <string_view>

namespace generated_metadata_8_2_0 {
using namespace teaql;

inline void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

inline std::string_view data_type(DataType type) {
    switch (type) {
    case DataType::Bool:
        return "Bool";
    case DataType::I64:
        return "I64";
    case DataType::U64:
        return "U64";
    case DataType::F64:
        return "F64";
    case DataType::Decimal:
        return "Decimal";
    case DataType::Text:
        return "Text";
    case DataType::LargeText:
        return "LargeText";
    case DataType::Json:
        return "Json";
    case DataType::Date:
        return "Date";
    case DataType::Timestamp:
        return "Timestamp";
    default:
        throw std::runtime_error("Unknown generated metadata data type");
    }
}

inline Json strings(Memory memory, std::span<const std::string_view> names) {
    Json::Array values(memory);
    for (auto name : names) {
        values.emplace_back(Json(memory, name));
    }
    return Json(memory, std::move(values));
}

class Observation {
public:
    explicit Observation(Memory memory)
        : memory_(memory), models_(memory), configuration_(memory), entities_(memory) {}

    template <class Model, class Fields>
    void add(UserContext& user_context, std::string_view module, std::string_view type) {
        check(user_context.memory_resource() == memory_, "Use the declared observation Context");
        auto descriptor = user_context.entity_descriptor<Model>();
        const auto& value = descriptor.read();
        const auto* symbols = Model::symbols();
        check(symbols != nullptr && value.symbols == symbols,
              "The model and descriptor share their immutable entity dictionary");
        check(symbols->validate(memory_).is_ok(), "The emitted dictionary is valid");
        auto position = std::find(models_.begin(), models_.end(), &symbols->model());
        auto model_index = static_cast<std::size_t>(position - models_.begin());
        if (position == models_.end()) {
            models_.push_back(&symbols->model());
        }
        const auto& layout = Model::field_layout(memory_);
        check(layout.field_count() == Fields::fields.size(),
              "Fixed metadata covers the loaded layout");

        Json::Object configuration(memory_);
        configuration.emplace("module", Json(memory_, module));
        configuration.emplace("type", Json(memory_, type));
        configuration.emplace("name", Json(memory_, value.name));
        configuration.emplace("table", Json(memory_, value.table_name));
        configuration.emplace(
            "service", value.data_service ? Json(memory_, *value.data_service) : Json(memory_));
        configuration.emplace("masks_declared", Json(memory_, value.audit_mask_fields_declared));
        configuration.emplace("indexed_layout", Json(memory_, true));
        configuration.emplace("limit",
                              value.audit_value_max_len
                                  ? Json(memory_, std::to_string(*value.audit_value_max_len))
                                  : Json(memory_));
        Json::Array masks(memory_);
        for (const auto& name : value.audit_mask_fields) {
            masks.emplace_back(Json(memory_, name));
        }
        configuration.emplace("masks", Json(memory_, std::move(masks)));
        Json::Array properties(memory_), native_properties(memory_);
        for (const auto& property : value.properties) {
            Json::Object item(memory_);
            item.emplace("name", Json(memory_, property.name));
            item.emplace("data_type", Json(memory_, data_type(property.data_type)));
            item.emplace("nullable", Json(memory_, property.nullable));
            item.emplace("column",
                         Json(memory_,
                              property.json_column_name ? *property.json_column_name
                                                        : property.column_name));
            item.emplace("id", Json(memory_, property.is_id));
            item.emplace("version", Json(memory_, property.is_version));
            item.emplace("max_length",
                         property.max_length ? Json(memory_, *property.max_length) : Json(memory_));
            item.emplace("precision",
                         property.numeric_precision ? Json(memory_, *property.numeric_precision)
                                                    : Json(memory_));
            item.emplace("scale",
                         property.numeric_scale ? Json(memory_, *property.numeric_scale)
                                                : Json(memory_));
            properties.emplace_back(Json(memory_, std::move(item)));
            Json::Object boundary(memory_);
            boundary.emplace("name", Json(memory_, property.name));
            boundary.emplace("integer32", Json(memory_, property.is_int32));
            boundary.emplace("context_root",
                             property.context_root_entity
                                 ? Json(memory_, *property.context_root_entity)
                                 : Json(memory_));
            auto index = layout.index(property.name);
            boundary.emplace("load_index",
                             index ? Json(memory_, static_cast<std::uint64_t>(*index))
                                   : Json(memory_));
            native_properties.emplace_back(Json(memory_, std::move(boundary)));
        }
        configuration.emplace("properties", Json(memory_, std::move(properties)));
        Json::Array relations(memory_);
        for (const auto& relation : value.relations) {
            Json::Object item(memory_);
            item.emplace("name", Json(memory_, relation.name));
            item.emplace("target", Json(memory_, relation.target_entity));
            item.emplace("local", Json(memory_, relation.local_key));
            item.emplace("foreign", Json(memory_, relation.foreign_key));
            item.emplace("many", Json(memory_, relation.many));
            item.emplace("attach", Json(memory_, relation.attach));
            item.emplace("delete_missing", Json(memory_, relation.delete_missing));
            relations.emplace_back(Json(memory_, std::move(item)));
        }
        configuration.emplace("relations", Json(memory_, std::move(relations)));
        configuration_.emplace_back(Json(memory_, std::move(configuration)));

        Json::Object entity(memory_);
        entity.emplace("module", Json(memory_, module));
        entity.emplace("type", Json(memory_, type));
        entity.emplace("name", Json(memory_, value.name));
        entity.emplace("layout_revision", Json(memory_, layout.revision()));
        entity.emplace("field_count",
                       Json(memory_, static_cast<std::uint64_t>(layout.field_count())));
        entity.emplace("parent",
                       value.joined_parent ? Json(memory_, value.joined_parent->read().name)
                                           : Json(memory_));
        Json::Array children(memory_);
        for (const auto& child : value.inheritance_children) {
            Json::Object item(memory_);
            item.emplace("name", Json(memory_, child.name));
            item.emplace("table", Json(memory_, child.table_name));
            item.emplace("id_column", Json(memory_, child.id_column));
            children.emplace_back(Json(memory_, std::move(item)));
        }
        entity.emplace("children", Json(memory_, std::move(children)));
        entity.emplace("properties", Json(memory_, std::move(native_properties)));
        Json::Object dictionary(memory_);
        dictionary.emplace("model", Json(memory_, static_cast<std::uint64_t>(model_index)));
        dictionary.emplace("entity", Json(memory_, symbols->entity().value));
        dictionary.emplace("fields", strings(memory_, symbols->fields()));
        dictionary.emplace("relations", strings(memory_, symbols->relations()));
        entity.emplace("symbols", Json(memory_, std::move(dictionary)));
        Json::Array fields(memory_);
        for (const auto& field : Fields::fields) {
            check(layout.index(field.model_key) == field.load_index &&
                      layout.index(field.query_key) == field.load_index &&
                      layout.index(field.member_name) == field.load_index &&
                      layout.index(field.column_name) == field.load_index,
                  "Every shared descriptor alias resolves to its original load index");
            bool indexed = field.mutation_slot.has_value();
            check(!indexed_ || *indexed_ == indexed, "All fields share the model's mutation mode");
            indexed_ = indexed;
            if (field.mutation_slot) {
                check(symbols->field(*field.mutation_slot) == field.mutation_key(),
                      "The mutation slot belongs to this exact dictionary");
            }
            Json::Object item(memory_);
            item.emplace("model_key", Json(memory_, field.model_key));
            item.emplace("query_key", Json(memory_, field.query_key));
            item.emplace("member_name", Json(memory_, field.member_name));
            item.emplace("column_name", Json(memory_, field.column_name));
            item.emplace("load_index", Json(memory_, static_cast<std::uint64_t>(field.load_index)));
            item.emplace("reference", Json(memory_, field.reference));
            item.emplace("mutation_slot",
                         field.mutation_slot ? Json(memory_, field.mutation_slot->value)
                                             : Json(memory_));
            fields.emplace_back(Json(memory_, std::move(item)));
        }
        entity.emplace("fixed_fields", Json(memory_, std::move(fields)));
        entities_.emplace_back(Json(memory_, std::move(entity)));

        auto instance_ref = user_context.make_ref<Model>();
        auto& instance = user_context.get(instance_ref);
        instance.updateId(41);
        auto key = instance.entity_key();
        check(key.symbols() == symbols, "Generated entity identity retains the model dictionary");
        auto changed = instance.changedId();
        check(changed && changed->try_u64() == 41,
              "Generated field reads retain the staged identity");
        auto row = std::move(instance).into_values();
        check(row.symbols() == symbols, "Typed generated values retain their row dictionary");
    }

    Json finish() {
        Json::Array models(memory_);
        for (const auto* model : models_) {
            models.push_back(strings(memory_, model->entities()));
        }
        Json::Object metadata(memory_);
        metadata.emplace("indexed_mutation", Json(memory_, indexed_.value_or(false)));
        metadata.emplace("models", Json(memory_, std::move(models)));
        metadata.emplace("entities", Json(memory_, std::move(entities_)));
        Json::Object result(memory_);
        result.emplace("configuration", Json(memory_, std::move(configuration_)));
        result.emplace("native_metadata", Json(memory_, std::move(metadata)));
        return Json(memory_, std::move(result));
    }

private:
    Memory memory_;
    Vector<const ModelSymbols*> models_;
    Json::Array configuration_, entities_;
    std::optional<bool> indexed_;
};
}
