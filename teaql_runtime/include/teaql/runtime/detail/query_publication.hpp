#pragma once
#include <teaql/runtime/context_binding.hpp>
#include <teaql/runtime/error.hpp>
#include <teaql/core/request.hpp>
#include <map>
#include <set>

namespace teaql::detail {
struct QueryPublicationState;

struct QueryPublicationLink {
    using allocator_type = Allocator;
    String property, storage;
    EntityDescriptor descriptor;
    QueryOperation operation;
    Ref<QueryPublicationState> target;

    QueryPublicationLink(std::allocator_arg_t,
                         Allocator,
                         std::string_view,
                         std::string_view,
                         const EntityDescriptor&,
                         const QueryOperation&,
                         Ref<QueryPublicationState>);
    QueryPublicationLink(std::allocator_arg_t, Allocator, const QueryPublicationLink&);
    QueryPublicationLink(std::allocator_arg_t, Allocator, QueryPublicationLink&&);
    QueryPublicationLink(QueryPublicationLink&&) noexcept = default;
    QueryPublicationLink& operator=(QueryPublicationLink&&);

    Memory memory_resource() const {
        return property.get_allocator().resource();
    }
};

struct QueryPublicationState {
    using allocator_type = Allocator;
    request::QuerySelection selection;
    Vector<QueryPublicationLink> links;

    QueryPublicationState(std::allocator_arg_t, Allocator, const request::QuerySelection&);
    QueryPublicationState(std::allocator_arg_t, Allocator, const QueryPublicationState&);
    QueryPublicationState(std::allocator_arg_t, Allocator, QueryPublicationState&&);
    QueryPublicationState(QueryPublicationState&&) noexcept = default;

    Memory memory_resource() const {
        return selection.memory_resource();
    }
};

struct QueryPublicationAccess;
class QueryPublicationResolver;

// A checked, non-owning identity for shared publication. Payload and links are
// Context-owned; copying this internal handle intentionally shares that identity.
class QueryPublication {
public:
    static QueryPublication create(UserContext&, const request::QuerySelection&);
    static QueryPublication create_global(UserContext&, const request::QuerySelection&);
    Memory memory_resource() const;
    request::QuerySelection base_selection() const;
    void publish(const request::QuerySelection&) const;
    Result<std::monostate, RuntimeError> bind(std::string_view property,
                                              std::string_view storage,
                                              const EntityDescriptor&,
                                              const QueryOperation&,
                                              const QueryPublication& target) const;
    Result<request::QuerySelection, RuntimeError> resolve() const;
    Result<QueryPublication, RuntimeError> freeze_to(UserContext&, bool global = false) const;
    QueryPublication rebind_global(UserContext&) const;

private:
    friend struct QueryPublicationAccess;
    friend class QueryPublicationResolver;

    QueryPublication(ContextBinding binding, Ref<QueryPublicationState> state)
        : binding_(binding), state_(state) {}

    ContextBinding binding_;
    Ref<QueryPublicationState> state_;
};

// Trusted runtime access also permits malformed-graph acceptance fixtures.
struct QueryPublicationAccess {
    static QueryPublicationState& state(const QueryPublication&);
    static Ref<QueryPublicationState> reference(const QueryPublication&);
    static QueryPublication from_reference(UserContext&, Ref<QueryPublicationState>);
    static Result<QueryPublicationState, RuntimeError> prepare_bind(const QueryPublication&,
                                                                    std::string_view property,
                                                                    std::string_view storage,
                                                                    const EntityDescriptor&,
                                                                    const QueryOperation&,
                                                                    const QueryPublication& target);
    static void commit(const QueryPublication&, QueryPublicationState&&);
};

// One execution-local resolver. Its allocator and returned snapshots borrow the
// destination Context. Destroy it before that Context closes.
class QueryPublicationResolver {
public:
    QueryPublicationResolver(UserContext&, Memory);
    QueryPublicationResolver(const QueryPublicationResolver&) = delete;
    QueryPublicationResolver& operator=(const QueryPublicationResolver&) = delete;
    Result<request::QuerySelection, RuntimeError> target(const QueryPublication&);
    Result<request::QuerySelection, RuntimeError> apply(request::QuerySelection,
                                                        std::span<const QueryPublicationLink>);

private:
    Result<request::QuerySelection, RuntimeError> target(Ref<QueryPublicationState>);
    ContextBinding binding_;
    Memory memory_;
    std::pmr::set<std::uint64_t> active_;
    std::pmr::map<std::uint64_t, request::QuerySelection> snapshots_;
};
}
