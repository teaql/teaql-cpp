#pragma once
#include <teaql/runtime/check_result.hpp>
#include <teaql/runtime/graph.hpp>
#include <teaql/runtime/entity_key.hpp>
#include <teaql/runtime/detail/ledger_keys.hpp>
#include <teaql/core/entity.hpp>
#include <typeindex>

namespace teaql {
inline constexpr std::string_view check_object_status_field = "__teaql_object_status";
enum class CheckObjectStatus { Create, Update, Unknown };
std::string_view check_object_status_name(CheckObjectStatus);
CheckObjectStatus check_object_status(const EntityValues&);
Value check_object_status_value(Memory, CheckObjectStatus);
void mark_entity_status(EntityValues&, CheckObjectStatus);
void clear_entity_status(EntityValues&);

class UserContext;

class Checker {
public:
    virtual ~Checker() = default;
    virtual std::string_view entity() const = 0;

    virtual std::span<const std::string_view> managed_context_fields() const {
        return {};
    }

    virtual std::span<const std::string_view> custom_context_fields() const {
        return {};
    }

    virtual void check_and_fix_for_mutation(const UserContext& user_context,
                                            EntityValues& values,
                                            const ObjectLocation& location,
                                            CheckResults& results,
                                            bool) const {
        check_and_fix(user_context, values, location, results);
    }

    virtual void check_and_fix(const UserContext&,
                               EntityValues&,
                               const ObjectLocation&,
                               CheckResults&) const = 0;
    virtual void required(const EntityValues&,
                          std::string_view field,
                          const ObjectLocation&,
                          CheckResults&) const;
    virtual void min_string_length(const EntityValues&,
                                   std::string_view field,
                                   std::size_t,
                                   const ObjectLocation&,
                                   CheckResults&) const;
    virtual void max_string_length(const EntityValues&,
                                   std::string_view field,
                                   std::size_t,
                                   const ObjectLocation&,
                                   CheckResults&) const;
};

using CheckerBorrow = ResourceBorrow<const Checker>;

class CheckerRegistry {
public:
    virtual ~CheckerRegistry() = default;
    virtual Memory memory_resource() const noexcept = 0;
    virtual std::optional<CheckerBorrow> checker(Memory, std::string_view entity) const = 0;
};

namespace detail {
using EntityDescriptorFactory = EntityDescriptor (*)(const UserContext&, Memory);
EntityDescriptor
context_entity_descriptor(const UserContext&, std::type_index, EntityDescriptorFactory);

template <TeaqlEntity T>
EntityDescriptor typed_entity_descriptor(const UserContext& user_context) {
    auto factory = +[](const UserContext& context, Memory memory) -> EntityDescriptor {
        if constexpr (requires {
                          { T::entity_descriptor(context) } -> std::same_as<EntityDescriptor>;
                      }) {
            return T::entity_descriptor(context);
        }
        if constexpr (!(requires {
                          { T::entity_descriptor(context) } -> std::same_as<EntityDescriptor>;
                      })) {
            return T::entity_descriptor(memory);
        }
    };
    return context_entity_descriptor(user_context, std::type_index(typeid(T)), factory);
}

Arena& checker_reference_origin(const UserContext&, std::uint64_t id);
Arena& checker_call_arena(const UserContext&);

// Synchronous callbacks cannot join their own stack during Context teardown.
class CheckerCallScope {
public:
    explicit CheckerCallScope(Arena& arena) {
        registration_.attach(arena, this, [](void*) noexcept {
            std::terminate();
        });
    }

private:
    Arena::Quiescence registration_;
};

template <class Owner, class T>
RegisteredResource checker_resource(Arena& destination, Owner& owner, T& object) {
    auto& origin = resource_arena(owner.memory_resource());
    auto slot = origin.slot_for_address(&object);
    if (!slot) {
        throw std::invalid_argument("Checker resources must be managed Context objects");
    }
    return ContextResources::entry(destination, owner.memory_resource(), object, slot);
}

template <class C, class Owner>
ResourceBorrow<const C> typed_checker_borrow(Allocator a, Owner& owner, C& checker) {
    auto registered = checker_resource(resource_arena(a.resource()), owner, checker);
    return ResourceBorrow<const C>(
        std::allocator_arg, a, checker, *registered.owner, registered.slot);
}

template <class C>
ResourceBorrow<const C>
typed_checker_borrow(Allocator a, const UserContext& user_context, Ref<C> reference) {
    auto& origin = checker_reference_origin(user_context, reference.id());
    auto& checker =
        *static_cast<C*>(origin.resolve(reference_slot(reference.id()), typeid(C), reference.id()));
    (void)ContextResources::entry(
        resource_arena(a.resource()), &origin, checker, reference_slot(reference.id()));
    return ResourceBorrow<const C>(
        std::allocator_arg, a, checker, origin, reference_slot(reference.id()));
}

std::optional<FieldSet> take_checker_fields(EntityValues&, std::string_view name);
bool missing_or_untyped_null(const Record&, std::string_view name);
bool missing_or_untyped_null(const MutationValues&, std::string_view name);
bool checker_business_field(Memory,
                            const EntityDescriptor&,
                            std::string_view,
                            std::span<const std::string_view> managed,
                            std::span<const std::string_view> custom);
std::optional<MutationValues>
checker_native_intent(Memory, std::optional<AnyRef>, const EntityKey&);
void checker_mapping_failure(const RuntimeError&, const ObjectLocation&, CheckResults&);
}

class InMemoryCheckerRegistry final : public CheckerRegistry {
public:
    using allocator_type = Allocator;

    InMemoryCheckerRegistry(std::allocator_arg_t, Allocator a) : checkers_(a.resource()) {}

    InMemoryCheckerRegistry(std::allocator_arg_t, Allocator a, const InMemoryCheckerRegistry& other)
        : checkers_(other.checkers_, a.resource()) {}

    InMemoryCheckerRegistry(const InMemoryCheckerRegistry&) = delete;

    Memory memory_resource() const noexcept override {
        return checkers_.get_allocator().resource();
    }

    template <class Owner, class C>
        requires std::derived_from<C, Checker>
    void register_checker(Owner& owner, C& checker) {
        auto r = memory_resource();
        auto registered = detail::checker_resource(detail::resource_arena(r), owner, checker);
        CheckerBorrow borrow(
            std::allocator_arg, Allocator(r), checker, *registered.owner, registered.slot);
        install(std::move(borrow));
    }

    template <class C>
        requires std::derived_from<C, Checker>
    void register_checker(const UserContext& context, Ref<C> reference) {
        auto& origin = detail::checker_reference_origin(context, reference.id());
        auto& checker = *static_cast<C*>(
            origin.resolve(detail::reference_slot(reference.id()), typeid(C), reference.id()));
        auto r = memory_resource();
        auto registered = detail::ContextResources::entry(
            detail::resource_arena(r), &origin, checker, detail::reference_slot(reference.id()));
        CheckerBorrow borrow(std::allocator_arg, Allocator(r), checker, origin, registered.slot);
        install(std::move(borrow));
    }

    template <class Owner, class C>
        requires std::derived_from<C, Checker>
    InMemoryCheckerRegistry& with_checker(Owner& owner, C& checker) & {
        register_checker(owner, checker);
        return *this;
    }

    template <class C>
        requires std::derived_from<C, Checker>
    InMemoryCheckerRegistry& with_checker(const UserContext& context, Ref<C> reference) & {
        register_checker(context, reference);
        return *this;
    }

    std::optional<CheckerBorrow> checker(Memory r, std::string_view entity) const override {
        auto found = checkers_.find(entity);
        if (found == checkers_.end()) {
            return {};
        }
        return detail::clone_in(r, found->second);
    }

private:
    friend class RuntimeModule;

    bool contains_checker(std::string_view entity) const {
        return checkers_.contains(entity);
    }

    void remove_checker(std::string_view entity) {
        auto found = checkers_.find(entity);
        if (found != checkers_.end()) {
            checkers_.erase(found);
        }
    }

    void install(CheckerBorrow borrow) {
        detail::CheckerCallScope active(detail::resource_arena(memory_resource()));
        String name(borrow.get().entity(), memory_resource());
        auto found = checkers_.find(name);
        if (found == checkers_.end()) {
            checkers_.emplace(std::move(name), std::move(borrow));
            return;
        }
        detail::assign_scoped(found->second, std::move(borrow));
    }

    std::pmr::map<String, CheckerBorrow, std::less<>> checkers_;
};

template <class T>
class TypedChecker {
public:
    virtual ~TypedChecker() = default;

    virtual bool separate_fix_and_check() const {
        return false;
    }

    virtual std::span<const std::string_view> managed_context_fields() const {
        return {};
    }

    virtual std::span<const std::string_view> custom_context_fields() const {
        return {};
    }

    virtual void fix_typed(
        const UserContext&, T&, CheckObjectStatus, const ObjectLocation&, CheckResults&) const {}

    virtual void check_typed(const UserContext&,
                             const T&,
                             CheckObjectStatus,
                             const ObjectLocation&,
                             CheckResults&,
                             bool) const {}

    virtual void check_and_fix_typed(
        const UserContext&, T&, CheckObjectStatus, const ObjectLocation&, CheckResults&) const = 0;

    virtual void check_fixed_values(const UserContext&,
                                    const EntityValues&,
                                    const ObjectLocation&,
                                    CheckResults&) const {}
};

// Generic construction does not confer an erased Checker capability. As in
// Rust, metadata is sufficient to construct a carrier; dispatch additionally
// requires an Entity, an explicit copy capability and matching typed logic.
template <class T, class C>
class TypedEntityChecker {
public:
    using allocator_type = Allocator;

    template <class Owner>
    TypedEntityChecker(std::allocator_arg_t, Allocator a, Owner& owner, C& checker)
        requires TeaqlEntity<T>
        : checker_(detail::typed_checker_borrow<C>(a, owner, checker)),
          name_(T::entity_descriptor(a.resource()).name, a.resource()) {}

    TypedEntityChecker(std::allocator_arg_t,
                       Allocator a,
                       const UserContext& user_context,
                       Ref<C> checker)
        requires TeaqlEntity<T>
        : checker_(detail::typed_checker_borrow<C>(a, user_context, checker)),
          name_(T::entity_descriptor(a.resource()).name, a.resource()) {}

    TypedEntityChecker(std::allocator_arg_t, Allocator a, const TypedEntityChecker& other)
        : checker_(std::allocator_arg, a, other.checker_), name_(other.name_, a.resource()) {}

    TypedEntityChecker(const TypedEntityChecker&) = delete;

    Memory memory_resource() const noexcept {
        return name_.get_allocator().resource();
    }

private:
    ResourceBorrow<const C> checker_;
    String name_;
};

template <Entity T, class C>
    requires(detail::domain_copyable<T> && std::derived_from<C, TypedChecker<T>>)
class TypedEntityChecker<T, C> final : public Checker {
public:
    using allocator_type = Allocator;

    template <class Owner>
    TypedEntityChecker(std::allocator_arg_t, Allocator a, Owner& owner, C& checker)
        : checker_(borrow(a, owner, checker)),
          name_(T::entity_descriptor(a.resource()).name, a.resource()) {}

    TypedEntityChecker(std::allocator_arg_t,
                       Allocator a,
                       const UserContext& context,
                       Ref<C> checker)
        : checker_(borrow(a, context, checker)),
          name_(T::entity_descriptor(a.resource()).name, a.resource()) {}

    TypedEntityChecker(std::allocator_arg_t, Allocator a, const TypedEntityChecker& other)
        : checker_(std::allocator_arg, a, other.checker_), name_(other.name_, a.resource()) {}

    TypedEntityChecker(const TypedEntityChecker&) = delete;

    Memory memory_resource() const noexcept {
        return name_.get_allocator().resource();
    }

    std::string_view entity() const override {
        return name_;
    }

    std::span<const std::string_view> managed_context_fields() const override {
        detail::CheckerCallScope active(detail::resource_arena(checker_.origin_memory_resource()));
        return checker_.get().managed_context_fields();
    }

    std::span<const std::string_view> custom_context_fields() const override {
        detail::CheckerCallScope active(detail::resource_arena(checker_.origin_memory_resource()));
        return checker_.get().custom_context_fields();
    }

    void check_and_fix(const UserContext& context,
                       EntityValues& values,
                       const ObjectLocation& location,
                       CheckResults& results) const override {
        check_and_fix_scoped(context, values, location, results, std::nullopt);
    }

    void check_and_fix_for_mutation(const UserContext& context,
                                    EntityValues& values,
                                    const ObjectLocation& location,
                                    CheckResults& results,
                                    bool changed) const override {
        check_and_fix_scoped(context, values, location, results, changed);
    }

private:
    void check_and_fix_scoped(const UserContext& context,
                              EntityValues& values,
                              const ObjectLocation& location,
                              CheckResults& results,
                              std::optional<bool> changed) const {
        detail::CheckerCallScope active(detail::checker_call_arena(context));
        // Validate before taking values, including when decoding would fail.
        (void)checker_.get();
        std::optional<detail::CheckerCallScope> checker_active;
        auto origin = checker_.origin_memory_resource();
        if (origin != &detail::checker_call_arena(context)) {
            checker_active.emplace(detail::resource_arena(origin));
        }
        auto r = values.memory_resource();
        const auto descriptor = detail::typed_entity_descriptor<T>(context);
        auto mapped = detail::map_checker_values(descriptor, values, false);
        if (!mapped) {
            detail::checker_mapping_failure(mapped.error(), location, results);
            return;
        }
        auto status = check_object_status(values);
        EntityValues original(std::move(values));
        auto loaded = detail::take_checker_fields(original, "_loaded_fields");
        auto dirty = detail::take_checker_fields(original, "_dirty_fields");
        if constexpr (requires { T::symbols(); }) {
            if (const auto* symbols = T::symbols()) {
                original.bind_symbols(*symbols);
            }
        }
        bool eligible = status == CheckObjectStatus::Create;
        if (!eligible) {
            const auto select_fields = [&]() {
                if (changed) {
                    eligible = *changed;
                    return;
                }
                auto business = [&](std::string_view field) {
                    return detail::checker_business_field(r,
                                                          descriptor,
                                                          field,
                                                          checker_.get().managed_context_fields(),
                                                          checker_.get().custom_context_fields());
                };
                const auto visit_fields = [&]() {
                    if (dirty) {
                        for (const auto& field : *dirty) {
                            eligible = eligible || business(field);
                        }
                        return;
                    }
                    for (const auto& [field, value] : original.named_entries()) {
                        eligible = eligible || business(field);
                    }
                };
                visit_fields();
            };
            select_fields();
        }
        auto decoded = T::from_compact_row(r, original.to_compact_row(r));
        if (!decoded) {
            values = std::move(original);
            String error("failed to materialize ", results.get_allocator().resource());
            error += name_;
            error += " for checker: ";
            error += decoded.error().to_string(error.get_allocator().resource());
            results.emplace_back(CheckRule::InvalidType, location);
            results.back().with_message(error);
            check_finalized_values(context, descriptor, values, location, results);
            return;
        }
        auto& entity = decoded.value();
        if (loaded) {
            entity.set_checker_loaded_fields(std::move(*loaded));
        }
        if (dirty) {
            auto checker_values = detail::clone_in(r, original);
            auto canonical = detail::map_checker_values(descriptor, checker_values, true);
            if (!canonical) {
                values = std::move(original);
                detail::checker_mapping_failure(canonical.error(), location, results);
                return;
            }
            FieldSet fields(r);
            for (const auto& field : *dirty) {
                auto canonical_field = detail::canonical_field_from_storage(r, descriptor, field);
                fields.emplace(canonical_field ? std::string_view(canonical_field.value())
                                               : std::string_view(field));
            }
            auto changes = checker_values.into_mutation_values(r);
            entity.set_checker_dirty_fields(std::move(fields), changes);
        }
        auto before = detail::clone_in(r, entity);
        auto before_values = std::move(before).into_values();
        std::optional<EntityKey> key;
        if (const auto* id = descriptor.id_property()) {
            if (const auto* found = before_values.get(id->name)) {
                key.emplace(std::allocator_arg, Allocator(r), name_, *found);
            }
        }
        auto intent = [&]() -> std::optional<MutationValues> {
            return key ? detail::checker_native_intent(r, entity.runtime_state_any(), *key)
                       : std::nullopt;
        };
        auto before_intent = intent();
        try {
            const auto apply_checker = [&]() {
                if (checker_.get().separate_fix_and_check()) {
                    if (eligible) {
                        checker_.get().fix_typed(context, entity, status, location, results);
                    }
                    checker_.get().check_typed(
                        context, entity, status, location, results, eligible);
                    return;
                }
                checker_.get().check_and_fix_typed(context, entity, status, location, results);
            };
            apply_checker();
        } catch (...) {
            values = std::move(original);
            (void)detail::map_checker_values(descriptor, values, true);
            throw;
        }
        auto after_intent = intent();
        auto after = std::move(entity).into_values();
        values = std::move(original);
        for (const auto& [field, value] : after.named_entries()) {
            const auto* found = before_values.get(field);
            if (!found || *found != value) {
                values.insert_named(field, Value(r, value));
            }
        }
        // Raw setters can retain exact NULL/type intent that native members
        // cannot represent. Only new Fix intent overrides direct typed edits.
        if (after_intent) {
            MutationValues changes(r);
            for (const auto& [field, value] : after_intent->named_entries()) {
                const auto* found = before_intent ? before_intent->get(field) : nullptr;
                if (!found || *found != value) {
                    changes.insert_named(field, Value(r, value));
                }
            }
            auto storage = detail::storage_values_from_ledger(r, descriptor, changes);
            if (!storage) {
                detail::checker_mapping_failure(storage.error(), location, results);
                return;
            }
            for (const auto& [field, value] : storage.value().named_entries()) {
                values.insert_named(field, Value(r, value));
            }
        }
        for (const auto& property : descriptor.properties) {
            if (property.nullable || property.is_id || property.is_version) {
                continue;
            }
            if (detail::missing_or_untyped_null(values.mutation_values(), property.name)) {
                auto path = detail::clone_in(results.get_allocator().resource(), location);
                auto canonical = detail::canonical_field_from_storage(r, descriptor, property.name);
                path.member(canonical ? std::string_view(canonical.value())
                                      : std::string_view(property.name));
                results.emplace_back(
                    CheckResult::required(results.get_allocator().resource(), std::move(path)));
            }
        }
        check_finalized_values(context, descriptor, values, location, results);
    }

    void check_finalized_values(const UserContext& context,
                                const EntityDescriptor& descriptor,
                                EntityValues& values,
                                const ObjectLocation& location,
                                CheckResults& results) const {
        auto mapped = detail::map_checker_values(descriptor, values, true);
        if (!mapped) {
            detail::checker_mapping_failure(mapped.error(), location, results);
            return;
        }
        auto first_model_result = results.size();
        checker_.get().check_fixed_values(context, values, location, results);
        for (auto index = first_model_result; index < results.size();) {
            bool duplicate = false;
            for (std::size_t prior = 0; prior < index; ++prior) {
                if (results[prior].rule == results[index].rule &&
                    results[prior].location == results[index].location) {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate) {
                results.erase(results.begin() + index);
                continue;
            }
            ++index;
        }
    }

    static ResourceBorrow<const C>
    borrow(Allocator a, const UserContext& context, Ref<C> reference) {
        return detail::typed_checker_borrow<C>(a, context, reference);
    }

    template <class Owner>
    static ResourceBorrow<const C> borrow(Allocator a, Owner& owner, C& checker) {
        return detail::typed_checker_borrow<C>(a, owner, checker);
    }

    ResourceBorrow<const C> checker_;
    String name_;
};
}
