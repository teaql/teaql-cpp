#include <teaql/runtime/detail/query_publication.hpp>
#include <algorithm>

namespace teaql::detail {
namespace {
QueryPublicationState& state(UserContext& user_context, Ref<QueryPublicationState> reference) {
    if (reference_global(reference.id())) {
        reference = user_context.rebind_global(reference);
    }
    return user_context.get(reference);
}

std::uint64_t identity(UserContext& user_context, Ref<QueryPublicationState> reference) {
    (void)state(user_context, reference);
    return (std::uint64_t(reference_global(reference.id())) << 32) | reference_slot(reference.id());
}

bool reaches(UserContext& user_context,
             Memory memory,
             Ref<QueryPublicationState> start,
             Ref<QueryPublicationState> needle) {
    const auto wanted = identity(user_context, needle);
    Vector<Ref<QueryPublicationState>> pending(memory);
    std::pmr::set<std::uint64_t> visited(memory);
    pending.push_back(start);
    while (!pending.empty()) {
        const auto current = pending.back();
        pending.pop_back();
        const auto key = identity(user_context, current);
        if (key == wanted) {
            return true;
        }
        if (!visited.insert(key).second) {
            continue;
        }
        const auto& published = state(user_context, current);
        if (published.memory_resource() != memory) {
            throw std::invalid_argument("Roll-up traversal requires an explicit destination copy");
        }
        for (const auto& link : published.links) {
            pending.push_back(link.target);
        }
    }
    return false;
}

bool grouped(const request::QuerySelection& selection) {
    return !selection.query.group_by_fields.empty() || !selection.query.aggregates.empty() ||
           selection.query.has_aggregate_projection() ||
           !selection.query_options.object_group_bys.empty();
}
}

QueryPublicationLink::QueryPublicationLink(std::allocator_arg_t,
                                           Allocator allocator,
                                           std::string_view property,
                                           std::string_view storage,
                                           const EntityDescriptor& descriptor,
                                           const QueryOperation& operation,
                                           Ref<QueryPublicationState> target)
    : property(property, allocator.resource()), storage(storage, allocator.resource()),
      descriptor(std::allocator_arg, allocator, descriptor),
      operation(std::allocator_arg, allocator, operation), target(target) {}

QueryPublicationLink::QueryPublicationLink(std::allocator_arg_t,
                                           Allocator allocator,
                                           const QueryPublicationLink& other)
    : QueryPublicationLink(std::allocator_arg,
                           allocator,
                           other.property,
                           other.storage,
                           other.descriptor,
                           other.operation,
                           other.target) {}

QueryPublicationLink::QueryPublicationLink(std::allocator_arg_t,
                                           Allocator allocator,
                                           QueryPublicationLink&& other)
    : QueryPublicationLink(move_to(allocator.resource(), std::move(other))) {}

QueryPublicationLink& QueryPublicationLink::operator=(QueryPublicationLink&& other) {
    return assign_scoped(*this, std::move(other));
}

QueryPublicationState::QueryPublicationState(std::allocator_arg_t,
                                             Allocator allocator,
                                             const request::QuerySelection& selection)
    : selection(std::allocator_arg, allocator, selection), links(allocator.resource()) {}

QueryPublicationState::QueryPublicationState(std::allocator_arg_t,
                                             Allocator allocator,
                                             const QueryPublicationState& other)
    : selection(std::allocator_arg, allocator, other.selection),
      links(other.links.begin(), other.links.end(), allocator.resource()) {}

QueryPublicationState::QueryPublicationState(std::allocator_arg_t,
                                             Allocator allocator,
                                             QueryPublicationState&& other)
    : QueryPublicationState(move_to(allocator.resource(), std::move(other))) {}

QueryPublication QueryPublication::create(UserContext& user_context,
                                          const request::QuerySelection& selection) {
    return QueryPublication(ContextBinding(user_context),
                            user_context.make_ref<QueryPublicationState>(selection));
}

QueryPublication QueryPublication::create_global(UserContext& user_context,
                                                 const request::QuerySelection& selection) {
    return QueryPublication(ContextBinding(user_context),
                            user_context.make_global<QueryPublicationState>(selection));
}

QueryPublicationState& QueryPublicationAccess::state(const QueryPublication& publication) {
    return detail::state(publication.binding_.get(), publication.state_);
}

Ref<QueryPublicationState> QueryPublicationAccess::reference(const QueryPublication& publication) {
    (void)state(publication);
    return publication.state_;
}

QueryPublication QueryPublicationAccess::from_reference(UserContext& user_context,
                                                        Ref<QueryPublicationState> reference) {
    if (reference_global(reference.id())) {
        reference = user_context.rebind_global(reference);
    }
    QueryPublication publication(ContextBinding(user_context), reference);
    (void)state(publication);
    return publication;
}

Memory QueryPublication::memory_resource() const {
    return QueryPublicationAccess::state(*this).memory_resource();
}

request::QuerySelection QueryPublication::base_selection() const {
    const auto& source = QueryPublicationAccess::state(*this);
    return request::QuerySelection(
        std::allocator_arg, Allocator(source.memory_resource()), source.selection);
}

void QueryPublication::publish(const request::QuerySelection& selection) const {
    auto& source = QueryPublicationAccess::state(*this);
    if (source.memory_resource() != selection.memory_resource()) {
        throw std::invalid_argument("Publication requires an explicit destination copy");
    }
    request::QuerySelection staged(
        std::allocator_arg, Allocator(source.memory_resource()), selection);
    source.selection = std::move(staged);
}

Result<std::monostate, RuntimeError> QueryPublication::bind(std::string_view property,
                                                            std::string_view storage,
                                                            const EntityDescriptor& descriptor,
                                                            const QueryOperation& operation,
                                                            const QueryPublication& target) const {
    auto prepared = QueryPublicationAccess::prepare_bind(
        *this, property, storage, descriptor, operation, target);
    if (!prepared) {
        return Result<std::monostate, RuntimeError>::err(memory_resource(),
                                                         std::move(prepared).error());
    }
    QueryPublicationAccess::commit(*this, std::move(prepared.value()));
    return Result<std::monostate, RuntimeError>::ok(memory_resource(), {});
}

Result<QueryPublicationState, RuntimeError>
QueryPublicationAccess::prepare_bind(const QueryPublication& publication,
                                     std::string_view property,
                                     std::string_view storage,
                                     const EntityDescriptor& descriptor,
                                     const QueryOperation& operation,
                                     const QueryPublication& target) {
    publication.binding_.require_same(target.binding_);
    auto& user_context = publication.binding_.get();
    auto& source = state(publication);
    const auto memory = source.memory_resource();
    if (memory != target.memory_resource() || memory != descriptor.memory_resource() ||
        memory != operation.memory_resource()) {
        throw std::invalid_argument("Roll-up inputs require an explicit destination copy");
    }
    if (reaches(user_context, memory, target.state_, publication.state_)) {
        return Result<QueryPublicationState, RuntimeError>::err(
            memory, RuntimeError::graph(memory, "cyclic roll-up configuration"));
    }
    QueryPublicationState staged(std::allocator_arg, Allocator(memory), source);
    auto cleared = request::clear_rollup_navigation(staged.selection.query, property, "id");
    if (!cleared) {
        return Result<QueryPublicationState, RuntimeError>::err(
            memory, RuntimeError::graph(memory, cleared.error()));
    }
    std::erase_if(staged.links, [&](const auto& link) {
        return link.property == property;
    });
    staged.links.emplace_back(property, storage, descriptor, operation, target.state_);
    if (std::find(staged.selection.query.group_by_fields.begin(),
                  staged.selection.query.group_by_fields.end(),
                  storage) == staged.selection.query.group_by_fields.end()) {
        staged.selection.query.group_by(storage);
    }
    return Result<QueryPublicationState, RuntimeError>::ok(memory, std::move(staged));
}

void QueryPublicationAccess::commit(const QueryPublication& publication,
                                    QueryPublicationState&& staged) {
    auto& source = state(publication);
    if (source.memory_resource() != staged.memory_resource()) {
        throw std::invalid_argument("Publication commit requires an explicit destination copy");
    }
    source.selection = std::move(staged.selection);
    source.links = std::move(staged.links);
}

Result<request::QuerySelection, RuntimeError> QueryPublication::resolve() const {
    auto& user_context = binding_.get();
    const auto& source = QueryPublicationAccess::state(*this);
    QueryPublicationResolver resolver(user_context, source.memory_resource());
    return resolver.apply(base_selection(), source.links);
}

Result<QueryPublication, RuntimeError> QueryPublication::freeze_to(UserContext& destination,
                                                                   bool global) const {
    auto snapshot = resolve();
    if (!snapshot) {
        return Result<QueryPublication, RuntimeError>::err(
            destination.memory_resource(),
            RuntimeError(
                std::allocator_arg, Allocator(destination.memory_resource()), snapshot.error()));
    }
    return Result<QueryPublication, RuntimeError>::ok(
        destination.memory_resource(),
        global ? create_global(destination, snapshot.value())
               : create(destination, snapshot.value()));
}

QueryPublication QueryPublication::rebind_global(UserContext& destination) const {
    if (!reference_global(state_.id())) {
        throw ReferenceError(
            ReferenceError::Kind::NotGlobal, state_.id(), std::source_location::current());
    }
    return QueryPublication(ContextBinding(destination), destination.rebind_global(state_));
}

QueryPublicationResolver::QueryPublicationResolver(UserContext& user_context, Memory memory)
    : binding_(user_context), memory_(memory), active_(memory), snapshots_(memory) {}

Result<request::QuerySelection, RuntimeError>
QueryPublicationResolver::target(const QueryPublication& publication) {
    binding_.require_same(publication.binding_);
    return target(publication.state_);
}

Result<request::QuerySelection, RuntimeError>
QueryPublicationResolver::target(Ref<QueryPublicationState> reference) {
    auto& user_context = binding_.get();
    const auto& source = state(user_context, reference);
    if (source.memory_resource() != memory_) {
        throw std::invalid_argument("Roll-up resolution requires an explicit destination copy");
    }
    const auto key = identity(user_context, reference);
    if (auto found = snapshots_.find(key); found != snapshots_.end()) {
        return Result<request::QuerySelection, RuntimeError>::ok(
            memory_,
            request::QuerySelection(std::allocator_arg, Allocator(memory_), found->second));
    }
    if (active_.size() >= 64 || !active_.insert(key).second) {
        return Result<request::QuerySelection, RuntimeError>::err(
            memory_,
            RuntimeError::graph(memory_, "cyclic or excessively deep roll-up configuration"));
    }
    QueryPublicationState frozen(std::allocator_arg, Allocator(memory_), source);
    auto selection = apply(std::move(frozen.selection), frozen.links);
    if (!selection) {
        return selection;
    }
    active_.erase(key);
    snapshots_.try_emplace(key, selection.value());
    return selection;
}

Result<request::QuerySelection, RuntimeError>
QueryPublicationResolver::apply(request::QuerySelection selection,
                                std::span<const QueryPublicationLink> links) {
    (void)binding_.get();
    if (selection.memory_resource() != memory_) {
        throw std::invalid_argument("Roll-up source requires an explicit destination copy");
    }
    for (const auto& link : links) {
        if (link.memory_resource() != memory_) {
            throw std::invalid_argument("Roll-up links require an explicit destination copy");
        }
        auto parent = target(link.target);
        if (!parent) {
            return parent;
        }
        if (parent.value().query.entity != link.descriptor.name) {
            return Result<request::QuerySelection, RuntimeError>::err(
                memory_,
                RuntimeError::graph(memory_, "roll-up target entity does not match its relation"));
        }
        if (!grouped(parent.value())) {
            request::QuerySelection captured(
                std::allocator_arg, Allocator(memory_), parent.value());
            auto query = std::move(captured).into_query();
            selection.query.and_filter(request::rollup_navigation_membership(
                memory_, link.property, link.storage, link.descriptor, query));
        }
        if (std::find(selection.query.group_by_fields.begin(),
                      selection.query.group_by_fields.end(),
                      link.storage) == selection.query.group_by_fields.end()) {
            selection.query.group_by(link.storage);
        }
        std::erase_if(selection.query_options.object_group_bys, [&](const auto& group) {
            return group.property_name == link.property;
        });
        selection.query_options.object_group_bys.emplace_back(
            link.property, link.storage, parent.value());
        selection.query_options.object_group_bys.back().with_operation(link.operation);
    }
    return Result<request::QuerySelection, RuntimeError>::ok(memory_, std::move(selection));
}
}
