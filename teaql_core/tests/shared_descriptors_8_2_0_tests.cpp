#include "indexed_mutation_values_observer_std.hpp"
#include <cstdio>
#include <cstdlib>
#include <new>
#include <thread>
#include <array>
#ifdef TEAQL_SHARED_DESCRIPTORS_MODULE
import teaql_runtime;
#else
#include <teaql/runtime/context.hpp>
#include <teaql/core/meta_debug.hpp>
#endif
#include "indexed_ledger_allocations.hpp"

namespace {
using namespace teaql;

void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

EntityDescriptor model(Memory r) {
    EntityDescriptor value(std::allocator_arg, Allocator(r), "School");
    PropertyDescriptor id(r, "id", DataType::U64);
    id.id().not_null();
    PropertyDescriptor version(r, "version", DataType::I64);
    version.version().not_null();
    PropertyDescriptor name(r, "name", DataType::Text, "Legacy Name");
    value.property(id).property(version).property(name);
    return value;
}

void sharing() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto original = model(r);
    EntityDescriptor copy(std::allocator_arg, Allocator(r), original);
    check(&original.read() == &copy.read() &&
              original.property_by_name("name") == copy.property_by_name("name"),
          "Readonly handle copies share the complete immutable payload");
    copy.table("custom_school");
    check(&original.read() != &copy.read() && original.read().table_name == "school_data" &&
              copy.read().table_name == "custom_school" &&
              original.property_by_name("name") != copy.property_by_name("name"),
          "A builder detaches every owned field before mutation");
    EntityDescriptor direct(std::allocator_arg, Allocator(r), original);
    direct.name = "Academy";
    direct.properties[2].column_name = "Different column";
    check(original.read().name == "School" &&
              original.property_by_name("name")->column_name == "Legacy Name" &&
              direct.read().name == "Academy",
          "Legacy field edits isolate copied metadata");
    auto before = detail::resource_arena(r).stats();
    unsigned matches = 0;
    {
        indexed_ledger_allocations::Measurement measurement;
        for (unsigned index = 0; index != 1000; ++index) {
            EntityDescriptor clone(std::allocator_arg, Allocator(r), original);
            if (&clone.read() == &original.read() && clone.property_by_name("name")) {
                ++matches;
            }
        }
    }
    check(matches == 1000 && indexed_ledger_allocations::calls == 0 &&
              before.issued_objects == detail::resource_arena(r).stats().issued_objects,
          "Warmed immutable descriptor clones/read allocate no heap storage or managed IDs");
}

void aliases() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto source = model(r);
    auto& escaped = source.properties[2];
    EntityDescriptor retained(std::allocator_arg, Allocator(r), source);
    escaped.column_name = "Edited through old reference";
    check(retained.property_by_name("name")->column_name == "Legacy Name" &&
              source.property_by_name("name")->column_name == "Edited through old reference",
          "A writable reference obtained before a clone cannot mutate that clone");
    String& name = source.name;
    EntityDescriptor string_copy(std::allocator_arg, Allocator(r), source);
    name = "Changed through raw string";
    check(string_copy.read().name == "School",
          "Concrete legacy string references receive the same isolation");
    source.freeze();
    EntityDescriptor frozen_copy(std::allocator_arg, Allocator(r), source);
    check(&frozen_copy.read() == &source.read(),
          "Publishing a snapshot restores allocation-free sharing");
}

void inheritance() {
    static_assert(
        std::same_as<decltype(std::declval<const EntityDescriptorData&>().joined_parent.get()),
                     const EntityDescriptor*>);
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto school = model(r);
    EntityDescriptor academy(std::allocator_arg, Allocator(r), "Academy");
    academy.inherits(school);
    academy.property("campus", DataType::Text);
    academy.inheritance_child("TrainingAcademy", "training", "id");
    EntityDescriptor training(std::allocator_arg, Allocator(r), "TrainingAcademy");
    training.inherits(academy);
    training.property("specialty", DataType::Text);
    auto storage = training.storage_descriptor(r);
    check(
        training.read().properties.size() == 5 &&
            training.inheritance_root().read().name == "School" &&
            storage.read().properties.size() == 2 && storage.read().properties[0].name == "id" &&
            storage.read().properties[1].name == "specialty" && !storage.read().joined_parent &&
            !storage.version_property() && storage.read().inheritance_children.empty(),
        "Physical storage keeps only local fields and repeated identity, with no joined parent/hints");
    auto academy_storage = academy.storage_descriptor(r);
    check(academy_storage.read().inheritance_children.empty() &&
              academy.read().inheritance_children.size() == 1,
          "Storage projection detaches subtype hints instead of modifying its source");
    academy.joined_parent->table("Changed parent storage");
    check(school.read().table_name == "school_data" &&
              academy.inheritance_root().read().table_name == "Changed parent storage" &&
              training.inheritance_root().read().table_name == "school_data",
          "Mutable parent access isolates both the child payload and the parent handle");
}

void lifetime() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto value = model(r);
    value.table("A deliberately long physical table name owned by the User");
    auto& retained = global.make<EntityDescriptor>(value);
    EntityDescriptor escaped(std::allocator_arg, Allocator(r), value);
    check(&retained.read() != &value.read() &&
              retained.read().table_name.data() != value.read().table_name.data(),
          "Foreign retention creates independent payloads and buffers");
    user_context.reset();
    unsigned rejected = 0;
    auto expired = [&](auto operation) {
        try {
            operation();
        } catch (const ReferenceError&) {
            ++rejected;
            return;
        }
        throw std::runtime_error("A checked descriptor touched a deleted Context");
    };
    expired([&] {
        (void)escaped.read();
    });
    expired([&] {
        (void)escaped.find_property("name");
    });
    expired([&] {
        escaped.table("unsafe");
    });
    expired([&] {
        (void)debug_string(global.memory_resource(), escaped);
    });
    expired([&] {
        (void)escaped.name.size();
    });
    expired([&] {
        EntityDescriptor copy(std::allocator_arg, Allocator(global.memory_resource()), escaped);
    });
    check(rejected == 6 && retained.read().table_name.size() > 32 &&
              retained.property_by_name("name"),
          "Checked descriptor operations expire and the explicit Global snapshot remains valid");
}

class Resource final : public std::pmr::memory_resource {
public:
    bool fail = false;
    std::size_t outstanding = 0;

private:
    void* do_allocate(std::size_t size, std::size_t alignment) override {
        if (fail) {
            throw std::bad_alloc();
        }
        auto* result = std::pmr::new_delete_resource()->allocate(size, alignment);
        outstanding += size;
        return result;
    }

    void do_deallocate(void* pointer, std::size_t size, std::size_t alignment) override {
        outstanding -= size;
        std::pmr::new_delete_resource()->deallocate(pointer, size, alignment);
    }

    bool do_is_equal(const memory_resource& other) const noexcept override {
        return this == &other;
    }
};

void failures() {
    Resource resource;
    {
        auto source = model(&resource);
        EntityDescriptor copy(std::allocator_arg, Allocator(&resource), source);
        const auto* shared = &source.read();
        resource.fail = true;
        bool failed = false;
        try {
            copy.table("mutation must first detach its metadata");
        } catch (const std::bad_alloc&) {
            failed = true;
        }
        resource.fail = false;
        check(failed && &source.read() == shared && &copy.read() == shared && source == copy,
              "A failed detach preserves both handle identity and complete source contents");
        copy.table("changed");
        check(copy != source, "The failed operation remains retryable");
    }
    check(resource.outstanding == 0,
          "Standalone explicit resources reclaim all descriptor cells and nested buffers");
}

void concurrent_clones() {
    auto r = std::pmr::new_delete_resource();
    auto source = model(r);
    std::array<std::thread, 4> workers;
    std::array<unsigned, 4> matches{};
    for (unsigned index = 0; index != workers.size(); ++index) {
        workers[index] = std::thread([&, index] {
            for (unsigned loop = 0; loop != 1000; ++loop) {
                EntityDescriptor copy(std::allocator_arg, Allocator(r), source);
                if (&copy.read() == &source.read() && copy.property_by_name("name")) {
                    ++matches[index];
                }
            }
        });
    }
    for (auto& worker : workers) {
        worker.join();
    }
    for (auto count : matches) {
        check(count == 1000,
              "Independent readonly handles share safely on an explicit thread-safe resource");
    }
}

struct CachedModel {
    static constexpr std::string_view ENTITY_NAME = "School";
    inline static unsigned calls = 0;

    static EntityDescriptor entity_descriptor(Memory memory) {
        ++calls;
        return model(memory);
    }
};

struct AllocationProbe {
    static constexpr std::string_view ENTITY_NAME = "SharedMetadataAllocationProbe";

    static EntityDescriptor entity_descriptor(Memory memory) {
        EntityDescriptor value(std::allocator_arg, Allocator(memory), ENTITY_NAME);
        value.table("shared_metadata_probe");
        PropertyDescriptor id(memory, "id", DataType::U64);
        id.id().not_null();
        PropertyDescriptor name(memory, "name", DataType::Text);
        name.not_null().with_max_length(100);
        value.property(id).property(name);
        return value;
    }
};

struct CachedChild {
    static constexpr std::string_view ENTITY_NAME = "Academy";

    static EntityDescriptor entity_descriptor(Memory memory) {
        EntityDescriptor value(std::allocator_arg, Allocator(memory), ENTITY_NAME);
        value.inherits(model(memory));
        return value;
    }

    static EntityDescriptor entity_descriptor(const UserContext& user_context) {
        auto parent = user_context.entity_descriptor<CachedModel>();
        EntityDescriptor value(
            std::allocator_arg, Allocator(user_context.memory_resource()), ENTITY_NAME);
        value.inherits(parent);
        value.property("campus", DataType::Text);
        return value;
    }
};

struct RetryModel {
    static constexpr std::string_view ENTITY_NAME = "Retry";
    inline static unsigned calls = 0;

    static EntityDescriptor entity_descriptor(Memory memory) {
        if (++calls == 1) {
            throw std::runtime_error("injected descriptor construction failure");
        }
        return EntityDescriptor(std::allocator_arg, Allocator(memory), ENTITY_NAME);
    }
};

void factories() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    CachedModel::calls = 0;
    auto original = user_context->entity_descriptor<CachedModel>();
    check(CachedModel::calls == 1, "The first trusted Context factory initializes one prototype");
    auto allocation_initial = user_context->entity_descriptor<AllocationProbe>();
    auto before = user_context->allocation_stats();
    unsigned matches = 0;
    {
        indexed_ledger_allocations::Measurement measurement;
        for (unsigned index = 0; index != 1000; ++index) {
            auto descriptor = user_context->entity_descriptor<AllocationProbe>();
            EntityDescriptor cloned(std::allocator_arg, Allocator(memory), descriptor);
            if (&descriptor.read() == &allocation_initial.read() &&
                &cloned.read() == &allocation_initial.read() && cloned.property_by_name("name")) {
                ++matches;
            }
        }
    }
    check(matches == 1000 && CachedModel::calls == 1 && indexed_ledger_allocations::calls == 0 &&
              before.issued_objects == user_context->allocation_stats().issued_objects,
          "Warmed model delivery, clones and reads allocate no heap objects or managed IDs");
    check(allocation_initial.read().properties.size() == 2 &&
              allocation_initial.property_by_name("name")->max_length == 100,
          "The warmed allocation case retains the unchanged Rust probe's model inputs");
    auto customized = user_context->entity_descriptor<CachedModel>();
    customized.table("custom");
    auto unchanged = user_context->entity_descriptor<CachedModel>();
    check(unchanged.read().table_name == "school_data" && &unchanged.read() == &original.read(),
          "Per-operation customization never changes a cached type prototype");
    auto child = user_context->entity_descriptor<CachedChild>();
    check(&child.inheritance_root().read() == &original.read() &&
              child.read().properties.size() == 4,
          "Context-aware factories retain the actual cached parent descriptor");
    RetryModel::calls = 0;
    bool failed = false;
    try {
        (void)user_context->entity_descriptor<RetryModel>();
    } catch (const std::runtime_error&) {
        failed = true;
    }
    auto retried = user_context->entity_descriptor<RetryModel>();
    check(failed && RetryModel::calls == 2 && retried.read().name == "Retry",
          "A failed type factory leaves no partial entry or construction guard");
    auto next_user_context = global.make_user_context();
    auto next = next_user_context->entity_descriptor<CachedModel>();
    check(CachedModel::calls == 2 && &next.read() != &original.read(),
          "No hidden cache shares Context-owned data across User lifetimes");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        check(argc == 2, "Select a shared-descriptor contract");
        auto action = std::string_view(argv[1]);
        if (action == "sharing") {
            sharing();
        } else if (action == "aliases") {
            aliases();
        } else if (action == "inheritance") {
            inheritance();
        } else if (action == "lifetime") {
            lifetime();
        } else if (action == "failures") {
            failures();
        } else if (action == "threads") {
            concurrent_clones();
        } else if (action == "factories") {
            factories();
        } else {
            throw std::invalid_argument("Unknown shared-descriptor contract");
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
