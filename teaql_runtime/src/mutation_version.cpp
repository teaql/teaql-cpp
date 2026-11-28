#include <teaql/runtime/detail/mutation_version.hpp>
#include <teaql/runtime/context.hpp>

namespace teaql::detail::mutation_version {
RuntimeError error(Memory resource, std::string_view entity, const MutationVersionError& cause) {
    CheckRule rule =
        cause.code == MutationVersionError::Code::InvalidDelete ? CheckRule::InvalidDeletionState
        : cause.code == MutationVersionError::Code::Exhausted   ? CheckRule::VersionExhausted
                                                                : CheckRule::InvalidVersionState;
    CheckResults results(resource);
    auto location = ObjectLocation::root(resource);
    location.member("version");
    auto& finding = results.emplace_back(rule, std::move(location));
    finding.with_entity_type(entity)
        .with_input_value(cause.version())
        .with_message(cause.to_string(resource));
    return RuntimeError::check(resource, std::move(results));
}

namespace {
using OptionalVersion = Result<std::optional<std::int64_t>, RuntimeError>;
using CoreTransition = ::teaql::mutation_version::Transition (*)(Memory, std::int64_t);

OptionalVersion optional_transition(Memory resource,
                                    std::string_view entity,
                                    std::optional<std::int64_t> version,
                                    CoreTransition transition) {
    if (!version) {
        return OptionalVersion::ok(resource, {});
    }
    auto result = transition(resource, *version);
    if (!result) {
        return OptionalVersion::err(resource, error(resource, entity, result.error()));
    }
    return OptionalVersion::ok(resource, result.value());
}
}

OptionalVersion
updated(Memory resource, std::string_view entity, std::optional<std::int64_t> version) {
    return optional_transition(resource, entity, version, ::teaql::mutation_version::updated);
}

OptionalVersion
deleted(Memory resource, std::string_view entity, std::optional<std::int64_t> version) {
    return optional_transition(resource, entity, version, ::teaql::mutation_version::deleted);
}

Result<std::int64_t, RuntimeError>
recovered(Memory resource, std::string_view entity, std::int64_t version) {
    auto result = ::teaql::mutation_version::recovered(resource, version);
    if (!result) {
        return Result<std::int64_t, RuntimeError>::err(resource,
                                                       error(resource, entity, result.error()));
    }
    return Result<std::int64_t, RuntimeError>::ok(resource, result.value());
}

RuntimeHookResult graph_input(const UserContext& user_context, const GraphNode& root) {
    auto resource = user_context.memory_resource();
    using Pending = std::pair<const GraphNode*, bool>;
    Vector<Pending> pending(resource);
    pending.emplace_back(&root, false);
    while (!pending.empty()) {
        auto [node, parent_is_create] = pending.back();
        pending.pop_back();
        if (node->operation == GraphOperation::Reference) {
            continue;
        }
        auto descriptor = user_context.require_entity(node->entity);
        if (!descriptor) {
            return RuntimeHookResult::err(resource, std::move(descriptor).error());
        }
        std::optional<std::int64_t> version;
        if (const auto* property = descriptor.value().get().version_property()) {
            if (auto found = node->values.fields.find(property->name);
                found != node->values.fields.end()) {
                version = found->second.try_i64();
            }
        }
        if (node->operation == GraphOperation::Remove) {
            auto admitted = deleted(resource, node->entity, version);
            if (!admitted) {
                return RuntimeHookResult::err(resource, std::move(admitted).error());
            }
            continue;
        }
        if (node->operation == GraphOperation::Recover) {
            if (!version) {
                return RuntimeHookResult::err(
                    resource,
                    RuntimeError::graph(resource,
                                        "recovery requires a loaded original tombstone version"));
            }
            auto admitted = recovered(resource, node->entity, *version);
            if (!admitted) {
                return RuntimeHookResult::err(resource, std::move(admitted).error());
            }
            for (auto relation = node->relations.rbegin(); relation != node->relations.rend();
                 ++relation) {
                for (auto child = relation->second.rbegin(); child != relation->second.rend();
                     ++child) {
                    pending.emplace_back(&*child, false);
                }
            }
            continue;
        }
        bool create = node->operation == GraphOperation::Create ||
                      (parent_is_create && node->operation == GraphOperation::Upsert);
        bool unchanged = node->dirty_fields && node->dirty_fields->empty();
        if (!create && !unchanged && version &&
            (*version != 0 || node->original_values || node->dirty_fields)) {
            auto admitted = updated(resource, node->entity, version);
            if (!admitted) {
                return RuntimeHookResult::err(resource, std::move(admitted).error());
            }
        }
        for (auto relation = node->relations.rbegin(); relation != node->relations.rend();
             ++relation) {
            for (auto child = relation->second.rbegin(); child != relation->second.rend();
                 ++child) {
                pending.emplace_back(&*child, create);
            }
        }
    }
    return RuntimeHookResult::ok(resource, {});
}
}
