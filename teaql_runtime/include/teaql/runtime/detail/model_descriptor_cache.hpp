#pragma once
#include <teaql/core/meta.hpp>
#include <algorithm>
#include <typeindex>

namespace teaql::detail {
// An explicit Context capability replaces Rust's process-static type cache.
// It owns no Context and its immutable payloads expire with the enclosing User.
class ModelDescriptorCache {
public:
    using allocator_type = Allocator;

    ModelDescriptorCache(std::allocator_arg_t, Allocator a)
        : scope_(a.resource()), values_(a.resource()), constructing_(a.resource()) {}

    template <class Model, class Factory>
    EntityDescriptor get(Factory&& factory) {
        return get(std::type_index(typeid(Model)), std::forward<Factory>(factory));
    }

    template <class Factory>
    EntityDescriptor get(std::type_index key, Factory&& factory) {
        auto memory = scope_.get();
        auto found = values_.find(key);
        if (found != values_.end()) {
            return EntityDescriptor(std::allocator_arg, Allocator(memory), found->second);
        }
        if (std::find(constructing_.begin(), constructing_.end(), key) != constructing_.end()) {
            throw std::logic_error("Recursive model descriptor construction");
        }
        constructing_.push_back(key);

        struct Guard {
            Vector<std::type_index>& stack;

            ~Guard() {
                stack.pop_back();
            }
        } guard{constructing_};

        EntityDescriptor published(std::allocator_arg, Allocator(memory), factory());
        published.freeze();
        auto entry = values_.try_emplace(key, std::move(published)).first;
        return EntityDescriptor(std::allocator_arg, Allocator(memory), entry->second);
    }

private:
    MetadataScope scope_;
    std::pmr::map<std::type_index, EntityDescriptor> values_;
    Vector<std::type_index> constructing_;
};
}
