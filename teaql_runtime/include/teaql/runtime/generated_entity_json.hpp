#pragma once
#include <teaql/runtime/entity_runtime.hpp>
#include <functional>

namespace teaql {
// Shared presentation traversal; generated code supplies field/relation mappings only.
class GeneratedEntityJson {
public:
    GeneratedEntityJson(Memory r,
                        EntityJsonTraversal& traversal,
                        std::string_view entity,
                        const void* address,
                        const EntityRuntimeState& root,
                        std::uint64_t id)
        : resource_(r), traversal_(traversal), entity_(entity), root_(root), id_(id),
          expand_(traversal.enter(entity, reinterpret_cast<std::uintptr_t>(address))), values_(r) {}

    GeneratedEntityJson(const GeneratedEntityJson&) = delete;

    ~GeneratedEntityJson() {
        traversal_.leave();
    }

    template <class Encode>
    void field(std::string_view name, Encode&& encode, bool loaded, bool identity) {
        if (loaded && (expand_ || identity)) {
            values_.insert_or_assign(String(name, resource_),
                                     Value(resource_, std::invoke(encode)));
        }
    }

    void dynamic(const Record& values) {
        if (!expand_) {
            return;
        }
        for (const auto& [name, value] : values) {
            String spelling(name, resource_);
            if (traversal_.is_strict_wire() && !name.starts_with('_') && !name.starts_with('#')) {
                spelling.insert(spelling.begin(), '_');
                if (values.contains(spelling) || reserved_alias(spelling)) {
                    traversal_.reject_dynamic_property_collision();
                    valid_ = false;
                    return;
                }
            }
            values_.insert_or_assign(std::move(spelling), Value(resource_, value));
        }
    }

    template <Entity T>
    void forward(std::string_view name, const T* embedded, bool loaded, const Value& local) {
        if (!expand_ || !valid_) {
            return;
        }
        if (embedded) {
            child(name, *embedded);
            return;
        }
        if (!loaded) {
            return;
        }
        const T* target = nullptr;
        const auto resolve_target = [&]() {
            if (const auto* edge = root_.resolve_relation_option<T>(entity_, id_, name)) {
                target = *edge ? &**edge : nullptr;
                return;
            }
            if (auto id = local.try_u64()) {
                target = root_.resolve_entity<T>(*id);
            }
        };
        resolve_target();
        if (target) {
            child(name, *target);
            return;
        }
        if (std::holds_alternative<std::monostate>(local.data)) {
            values_.insert_or_assign(String(name, resource_), Value(resource_));
        }
    }

    template <Entity T>
    void reverse_one(std::string_view name, bool loaded) {
        if (expand_ && valid_ && loaded) {
            if (const auto* edge = root_.resolve_relation_option<T>(entity_, id_, name)) {
                if (*edge) {
                    child(name, **edge);
                    return;
                }
                values_.insert_or_assign(String(name, resource_), Value(resource_));
            }
        }
    }

    template <Entity T>
    void reverse_one(std::string_view name, bool loaded, const T* embedded) {
        if (!expand_ || !valid_) {
            return;
        }
        if (embedded) {
            child(name, *embedded);
            return;
        }
        reverse_one<T>(name, loaded);
        if (loaded && valid_ && !root_.resolve_relation_option<T>(entity_, id_, name)) {
            values_.insert_or_assign(String(name, resource_), Value(resource_));
        }
    }

    template <Entity T>
    void reverse_many(std::string_view name, bool loaded) {
        if (expand_ && valid_ && loaded) {
            if (const auto* list = root_.resolve_relation_list<T>(entity_, id_, name)) {
                children(name, *list);
            }
        }
    }

    template <Entity T>
    void reverse_many(std::string_view name, bool loaded, const SmartList<T>* embedded) {
        if (!expand_ || !valid_) {
            return;
        }
        if (embedded && embedded->is_loaded) {
            children(name, *embedded);
            return;
        }
        reverse_many<T>(name, loaded);
    }

    std::optional<Record> finish_values(const DynamicFieldValues* fields) {
        if (!valid_ || traversal_.failure()) {
            return std::nullopt;
        }
        for (std::string_view name : {"_comment",
                                      "_dirty_fields",
                                      "_original_values",
                                      "_is_new",
                                      "_is_deleted",
                                      "_is_recovered"}) {
            auto found = values_.find(name);
            if (found != values_.end()) {
                values_.erase(found);
            }
        }
        if (traversal_.includes_lifecycle() &&
            root_.is_new(EntityKey(
                std::allocator_arg, Allocator(resource_), entity_, Value(resource_, id_)))) {
            values_.emplace("_is_new", Value(resource_, true));
        }
        if (expand_) {
            if (const auto name = root_.loaded_runtime_type(entity_)) {
                values_.insert_or_assign(String("_type_", resource_), Value(resource_, *name));
            }
        }
        if (expand_ && fields) {
            for (const auto& [code, value] : fields->values()) {
                String name("#", resource_);
                name += code;
                values_.insert_or_assign(std::move(name), Value(resource_, value));
            }
        }
        return std::move(values_);
    }

    std::optional<Json> finish(const DynamicFieldValues* fields) {
        auto values = finish_values(fields);
        if (!values) {
            return std::nullopt;
        }
        return record_to_json_value(resource_, *values);
    }

private:
    static bool reserved_alias(std::string_view name) {
        return name == "_comment" || name == "_dirty_fields" || name == "_original_values" ||
               name == "_is_new" || name == "_is_deleted";
    }

    template <Entity T>
    std::optional<Value> child_value(const T& entity) {
        if constexpr (requires { entity.borrowed_json_values(resource_, traversal_); }) {
            if (auto record = entity.borrowed_json_values(resource_, traversal_)) {
                return Value(resource_, std::move(*record));
            }
        }
        if (!traversal_.is_strict_wire()) {
            if (auto json = entity.borrowed_json(resource_, traversal_)) {
                return Value(resource_, std::move(*json));
            }
        }
        return std::nullopt;
    }

    template <Entity T>
    void children(std::string_view name, const SmartList<T>& list) {
        Value::List values(resource_);
        values.reserve(list.data.size());
        for (const auto& item : list.data) {
            auto value = child_value(item);
            if (!value) {
                valid_ = false;
                return;
            }
            values.emplace_back(std::move(*value));
        }
        values_.insert_or_assign(String(name, resource_), Value(resource_, std::move(values)));
    }

    template <Entity T>
    void child(std::string_view name, const T& entity) {
        auto value = child_value(entity);
        if (!value) {
            valid_ = false;
            return;
        }
        values_.insert_or_assign(String(name, resource_), std::move(*value));
    }

    Memory resource_;
    EntityJsonTraversal& traversal_;
    std::string_view entity_;
    const EntityRuntimeState& root_;
    std::uint64_t id_;
    bool expand_;
    bool valid_ = true;
    Record values_;
};
}
