#include <teaql/runtime/detail/data_service/data_service.hpp>
#include <charconv>

namespace teaql::detail {
void record_query_metadata(const UserContext&, SqlIntentRedactions*, const ExecutionMetadata&);

namespace {
struct ContextObserver {
    using allocator_type = Allocator;
    ResourceBorrow<const UserContext> context;
    std::optional<ResourceBorrow<SqlIntentRedactions>> query_privacy;

    ContextObserver(std::allocator_arg_t,
                    Allocator a,
                    const UserContext& context,
                    const std::optional<ResourceBorrow<SqlIntentRedactions>>& privacy = {})
        : context(std::allocator_arg, a, context, resource_arena(context.memory_resource())),
          query_privacy(clone_in(a.resource(), privacy)) {}

    ContextObserver(std::allocator_arg_t, Allocator a, const ContextObserver& other)
        : context(std::allocator_arg, a, other.context),
          query_privacy(clone_in(a.resource(), other.query_privacy)) {}

    void operator()(ExecutionMetadata value) const {
        record_query_metadata(
            context.get(), query_privacy ? &query_privacy->get() : nullptr, value);
    }
};
}

void UserContextMetadata::with_query_privacy(SqlIntentRedactions& privacy) {
    auto r = memory_resource();
    auto entry = ContextResources::entry(resource_arena(r), privacy.memory_resource(), privacy);
    query_privacy_.emplace(std::allocator_arg, Allocator(r), privacy, *entry.owner, entry.slot);
}

void UserContextMetadata::record_metadata_log(const ExecutionMetadata& value) const {
    record_query_metadata(context(), query_privacy_ ? &query_privacy_->get() : nullptr, value);
}

Vector<const EntityDescriptor*> UserContextMetadata::all_entities(Memory r) const {
    if (!resource_arena(context().memory_resource()).can_lend_to(resource_arena(r))) {
        throw std::invalid_argument("Context metadata view cannot escape its owning Context");
    }
    auto entities = context().all_entities();
    return Vector<const EntityDescriptor*>(entities.begin(), entities.end(), r);
}

std::optional<ExecutionObserver> UserContextMetadata::query_diagnostic_observer(Memory r) const {
    if (!capture_execution_metadata()) {
        return {};
    }
    return ExecutionObserver(
        std::allocator_arg,
        Allocator(r),
        ContextObserver(std::allocator_arg, Allocator(r), context(), query_privacy_));
}

std::optional<ExecutionObserver> UserContextMetadata::mutation_diagnostic_observer(Memory r) const {
    if (!context().sql_log_options().mutation && !context().records_sql_diagnostics()) {
        return {};
    }
    return ExecutionObserver(std::allocator_arg,
                             Allocator(r),
                             ContextObserver(std::allocator_arg, Allocator(r), context()));
}

std::optional<String> resolve_final_comment(const UserContext& context,
                                            std::span<const TraceNode> trace,
                                            std::optional<std::string_view> comment) {
    auto r = context.memory_resource();
    String business(r);
    const auto render_trace = [&]() {
        if (!trace.empty()) {
            for (const auto& node : trace) {
                if (!business.empty()) {
                    business += " -> ";
                }
                business += node.entity_type;
                business += '(';
                const auto append_business_id = [&]() {
                    if (node.entity_id) {
                        char buffer[32];
                        auto result =
                            std::to_chars(buffer, buffer + sizeof(buffer), *node.entity_id);
                        business.append(buffer, result.ptr);
                        return;
                    }
                    business += "pending";
                };
                append_business_id();
                business += "): ";
                business += node.comment;
            }
            return;
        }
        if (comment) {
            business = *comment;
        }
    };
    render_trace();
    auto user = context.user_identifier();
    String out(r);
    const auto append_user = [&]() {
        if (user && !user->empty()) {
            out += '[';
            out += *user;
            out += ']';
            if (!business.empty()) {
                out += ' ';
                out += business;
            }
            return;
        }
        out = std::move(business);
    };
    append_user();
    if (out.empty()) {
        return {};
    }
    return out;
}
}

namespace teaql::detail {
void record_query_metadata(const UserContext& context,
                           SqlIntentRedactions* intent,
                           const ExecutionMetadata& value) {
    if (!intent) {
        context.record_metadata_log(value);
        return;
    }
    auto r = context.memory_resource();
    auto metadata = clone_in(r, value);
    auto inherit = [&](auto&& self, ExecutionMetadata& item) -> void {
        if (!item.statements.empty()) {
            for (auto& child : item.statements) {
                self(self, child);
            }
            return;
        }
        item.sql_log.intent_redactions.extend(*intent);
        *intent = SqlIntentRedactions::from_bindings(
            r,
            item.sql_log,
            item.params,
            item.parameterized_query ? std::string_view(*item.parameterized_query)
                                     : std::string_view{});
    };
    inherit(inherit, metadata);
    context.record_metadata_log(metadata);
}
}
