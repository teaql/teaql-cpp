#pragma once

namespace finalized_consumers_fixture {
using namespace teaql;

inline constexpr auto& model = ModelSymbols::literal<struct Generation, "Item", "Customer">();
inline constexpr auto& symbols = EntitySymbols::literal<
    struct ItemDefinition,
    model,
    EntityTypeId{0},
    SymbolNames<"customer", "customer_id", "display_name", "id", "version">>();

struct Item : EntityDefaults<Item> {
    using allocator_type = Allocator;
    static constexpr std::string_view ENTITY_NAME = "Item";
    inline static unsigned context_factory_calls = 0;
    std::uint64_t id = 1;
    std::optional<String> display_name;
    Memory resource;
    std::optional<FieldSet> loaded, dirty;

    Item(std::allocator_arg_t, Allocator allocator) : resource(allocator.resource()) {}

    Item(std::allocator_arg_t, Allocator allocator, const Item& other)
        : id(other.id), display_name(detail::clone_in(allocator.resource(), other.display_name)),
          resource(allocator.resource()), loaded(detail::clone_in(resource, other.loaded)),
          dirty(detail::clone_in(resource, other.dirty)) {}

    Item(std::allocator_arg_t, Allocator allocator, Item&& other)
        : Item(detail::move_to(allocator.resource(), std::move(other))) {}

    Item(const Item&) = delete;
    Item(Item&&) noexcept = default;

    Memory memory_resource() const {
        return resource;
    }

    static constexpr const EntitySymbols* symbols() {
        return &finalized_consumers_fixture::symbols;
    }

    static EntityDescriptor entity_descriptor(Memory memory) {
        EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), ENTITY_NAME);
        descriptor.with_symbols(*symbols());
        descriptor.property("id", DataType::U64).id().not_null();
        descriptor.property("display_name", DataType::Text);
        descriptor.property("version", DataType::I64).version();
        descriptor.property("customer_id", DataType::U64);
        return descriptor;
    }

    static EntityDescriptor entity_descriptor(const UserContext& user_context) {
        ++context_factory_calls;
        return entity_descriptor(user_context.memory_resource());
    }

    static Result<Item, EntityError> from_compact_row(Memory memory, CompactRow row) {
        Item value(std::allocator_arg, Allocator(memory));
        if (const auto* id = row.get("id"); id && id->try_u64()) {
            value.id = *id->try_u64();
        }
        if (const auto* name = row.get("display_name"); name && !name->is_null()) {
            const auto text = name->try_text();
            if (!text) {
                return Result<Item, EntityError>::err(memory,
                                                      EntityError(std::allocator_arg,
                                                                  Allocator(memory),
                                                                  ENTITY_NAME,
                                                                  "display_name must be Text"));
            }
            value.display_name.emplace(*text, memory);
        }
        return Result<Item, EntityError>::ok(memory, std::move(value));
    }

    void set_checker_loaded_fields(FieldSet fields) {
        loaded.emplace(std::move(fields));
    }

    void set_checker_dirty_fields(FieldSet fields, const MutationValues&) {
        dirty.emplace(std::move(fields));
    }

    MutationValues into_values() && {
        auto values = MutationValues::indexed_with_capacity(resource, *symbols(), 2);
        values.insert_named("id", Value(resource, id));
        values.insert_named("display_name",
                            display_name ? Value(resource, *display_name) : Value(resource));
        return values;
    }
};

static_assert(Entity<Item>);

struct Logic final : TypedChecker<Item> {
    using allocator_type = Allocator;
    String action;
    mutable unsigned fix_calls = 0, check_calls = 0, finalized_calls = 0;
    mutable bool finalized_bound = false;

    Logic(std::allocator_arg_t, Allocator allocator, std::string_view action = "keep")
        : action(action, allocator.resource()) {}

    bool separate_fix_and_check() const override {
        return true;
    }

    void fix_typed(const UserContext&,
                   Item& item,
                   CheckObjectStatus,
                   const ObjectLocation&,
                   CheckResults&) const override {
        ++fix_calls;
        if (action == "fix") {
            item.display_name.emplace("fixed", item.memory_resource());
        } else if (action == "throw") {
            throw std::runtime_error("Customer Fix failed");
        }
    }

    void check_typed(const UserContext&,
                     const Item&,
                     CheckObjectStatus,
                     const ObjectLocation&,
                     CheckResults&,
                     bool) const override {
        ++check_calls;
    }

    void check_and_fix_typed(const UserContext&,
                             Item&,
                             CheckObjectStatus,
                             const ObjectLocation&,
                             CheckResults&) const override {}

    void check_fixed_values(const UserContext&,
                            const EntityValues& values,
                            const ObjectLocation& location,
                            CheckResults& results) const override {
        ++finalized_calls;
        finalized_bound = values.symbols() == Item::symbols();
        if (action == "reject") {
            results.emplace_back(CheckResult::required(
                values.memory_resource(),
                detail::clone_in(values.memory_resource(), location).member("display_name")));
        }
    }
};

inline EntityValues input(Memory memory) {
    EntityValues values(std::allocator_arg, Allocator(memory));
    values.insert_named("id", Value(memory, std::uint64_t{1}));
    return values;
}

inline void install_metadata(UserContext& user_context) {
    auto& metadata = user_context.make<InMemoryMetadataStore>();
    metadata.register_entity(Item::entity_descriptor(user_context.memory_resource()));
    user_context.set_metadata(user_context, metadata);
    user_context.disable_sql_log();
}
}
