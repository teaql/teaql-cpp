#include <teaql/runtime/detail/query_publication.hpp>
#include <iostream>

namespace {
using namespace teaql;
using detail::QueryPublication;
using detail::QueryPublicationAccess;
using detail::QueryPublicationResolver;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

request::QuerySelection selection(Memory memory, std::string_view entity) {
    SelectQuery query(std::allocator_arg, Allocator(memory), entity);
    return request::QuerySelection(std::allocator_arg, Allocator(memory), query);
}

void bind(const QueryPublication& source,
          const QueryPublication& target,
          std::string_view entity = "Parent") {
    auto memory = source.memory_resource();
    EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), entity);
    auto operation =
        QueryOperation::create(memory, QueryOperationKind::Aggregate, "roll_up_to_parent");
    operation.with_relation("parent");
    auto result = source.bind("parent", "parent_id", descriptor, operation, target);
    check(bool(result), "Bind an acyclic same-domain publication");
}

void graph_cases(UserContext& user_context) {
    auto memory = user_context.memory_resource();
    auto base = selection(memory, "Child");
    auto source = QueryPublication::create(user_context, base);
    check(source.resolve().value() == base, "Ordinary selection needs no shared state");
    auto parent = QueryPublication::create(user_context, selection(memory, "Parent"));
    {
        QueryPublicationResolver resolver(user_context, memory);
        auto first = resolver.target(parent);
        parent.publish(selection(memory, "Changed"));
        check(first && resolver.target(parent).value() == first.value(),
              "Each target is frozen once in an execution-local resolver");
        QueryPublicationResolver next(user_context, memory);
        check(next.target(parent).value().query.entity == "Changed",
              "The next resolution sees publication updates");
    }
    parent.publish(selection(memory, "Parent"));
    bind(source, parent);
    auto& parent_state = QueryPublicationAccess::state(parent);
    EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), "Parent");
    auto operation =
        QueryOperation::create(memory, QueryOperationKind::Aggregate, "roll_up_to_parent");
    operation.with_relation("parent");
    parent_state.links.emplace_back(
        "parent", "parent_id", descriptor, operation, QueryPublicationAccess::reference(parent));
    auto cyclic = source.resolve();
    check(!cyclic && cyclic.error().kind() == RuntimeError::Kind::Graph &&
              cyclic.error().message() == "cyclic or excessively deep roll-up configuration",
          "Malformed private cycles fail with the source Graph error before execution");
    parent_state.links.clear();
    auto before = source.base_selection();
    auto refused = parent.bind("parent", "parent_id", descriptor, operation, source);
    check(!refused && refused.error().message() == "cyclic roll-up configuration" &&
              source.base_selection() == before && parent_state.links.empty(),
          "Public binding rejects a cycle before any graph mutation");
    auto wrong = QueryPublication::create(user_context, selection(memory, "AnotherType"));
    auto mismatch = QueryPublication::create(user_context, selection(memory, "Child"));
    bind(mismatch, wrong);
    auto error = mismatch.resolve();
    check(!error && error.error().kind() == RuntimeError::Kind::Graph &&
              error.error().message() == "roll-up target entity does not match its relation",
          "Target metadata mismatch remains a source Graph error");
    for (bool expression_projection : {false, true}) {
        auto grouped = selection(memory, "Parent");
        if (expression_projection) {
            grouped.query.project_expr("count", Expr::count_all(memory));
        } else {
            grouped.query.group_by("platform_id");
        }
        parent.publish(grouped);
        auto result = source.resolve();
        check(result && !result.value().query.predicate &&
                  result.value().relation_filters.empty() &&
                  result.value().query_options.object_group_bys.size() == 1,
              "A statistical parent supplies layered grouping instead of an identity subquery");
    }
    auto independent = selection(memory, "Child");
    auto filter = selection(memory, "Parent");
    filter.query.filter(Expr::eq(memory, "id", std::int64_t(7)));
    independent.relation_filters.emplace_back("parent", filter);
    auto protected_source = QueryPublication::create(user_context, independent);
    parent.publish(selection(memory, "Parent"));
    bind(protected_source, parent);
    auto resolved = protected_source.resolve();
    check(resolved && resolved.value().relation_filters == independent.relation_filters,
          "Independent relation-filter metadata survives navigation");
    for (std::size_t levels : {64, 65}) {
        Vector<QueryPublication> chain(memory);
        for (std::size_t index = 0; index <= levels; ++index) {
            chain.push_back(QueryPublication::create(user_context, selection(memory, "Parent")));
        }
        for (std::size_t index = 0; index < levels; ++index) {
            bind(chain[index], chain[index + 1]);
        }
        auto result = chain.front().resolve();
        check(bool(result) == (levels == 64),
              "The source's 64-target resolution boundary is preserved");
        if (!result) {
            check(result.error().kind() == RuntimeError::Kind::Graph &&
                      result.error().message() ==
                          "cyclic or excessively deep roll-up configuration",
                  "Excessive depth reports the precise Graph error");
        }
    }
}

void lifetime_cases() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto next_user_context = global.make_user_context();
    auto escaped = [&] {
        auto memory = user_context->memory_resource();
        graph_cases(*user_context);
        auto base = selection(memory, "Child");
        String text(8192, 'x', memory);
        base.query.comment(text);
        auto source = QueryPublication::create(*user_context, base);
        auto parent = QueryPublication::create(*user_context, selection(memory, "Parent"));
        bind(source, parent);
        auto foreign = QueryPublication::create(
            *next_user_context, selection(next_user_context->memory_resource(), "Parent"));
        auto descriptor = EntityDescriptor(std::allocator_arg, Allocator(memory), "Parent");
        auto operation =
            QueryOperation::create(memory, QueryOperationKind::Aggregate, "roll_up_to_parent");
        auto before = source.base_selection();
        bool rejected = false;
        try {
            source.bind("parent", "parent_id", descriptor, operation, foreign);
        } catch (const ReferenceError&) {
            rejected = true;
        }
        check(rejected && source.base_selection() == before, "Foreign Context admission is atomic");
        auto global_parent =
            QueryPublication::create_global(*user_context, selection(memory, "Parent"));
        rejected = false;
        try {
            source.bind("parent", "parent_id", descriptor, operation, global_parent);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        check(rejected && source.base_selection() == before,
              "Mixed allocation domains require explicit copies");
        rejected = false;
        try {
            source.publish(selection(next_user_context->memory_resource(), "Child"));
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        check(rejected && source.base_selection() == before,
              "Publishing foreign data cannot change a live state");
        auto global_snapshot = source.freeze_to(*user_context, true);
        auto destination_snapshot = source.freeze_to(*next_user_context);
        check(global_snapshot && destination_snapshot,
              "Explicit deep freezes select destination scopes");
        auto global_source = QueryPublication::create_global(*user_context, base);
        bind(global_source, global_parent);
        return std::tuple(source,
                          std::move(global_snapshot).value(),
                          std::move(destination_snapshot).value(),
                          global_source);
    }();
    user_context.reset();
    for (const auto& publication :
         {std::get<0>(escaped), std::get<1>(escaped), std::get<3>(escaped)}) {
        bool expired = false;
        try {
            (void)publication.resolve();
        } catch (const ReferenceError&) {
            expired = true;
        }
        check(expired, "Publication handles never keep their User Context alive");
    }
    auto rebound = std::get<1>(escaped).rebind_global(*next_user_context);
    auto result = rebound.resolve();
    check(result && result.value().query.comment_text &&
              result.value().query.comment_text->size() == 8192 &&
              result.value().query.comment_text->get_allocator().resource() ==
                  global.memory_resource() &&
              QueryPublicationAccess::state(rebound).links.empty(),
          "Global freeze retains nested data and detaches live source links");
    check(std::get<2>(escaped).resolve().value().query.comment_text->size() == 8192,
          "An explicit destination User freeze survives source deletion");
    auto live_global = std::get<3>(escaped).rebind_global(*next_user_context);
    check(bool(live_global.resolve()),
          "Explicit Global rebinding resolves nested Global target identities");
    result = Result<request::QuerySelection, RuntimeError>::ok(
        global.memory_resource(), selection(global.memory_resource(), "Released"));
    next_user_context.reset();
    check(global.live_user_bytes() == 0,
          "All User publication state and resolver storage is reclaimed");
}

class FailingResource : public std::pmr::memory_resource {
public:
    bool fail = false;

private:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (fail) {
            throw std::bad_alloc();
        }
        return std::pmr::new_delete_resource()->allocate(bytes, alignment);
    }

    void do_deallocate(void* pointer, std::size_t bytes, std::size_t alignment) override {
        std::pmr::new_delete_resource()->deallocate(pointer, bytes, alignment);
    }

    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

void failed_publication() {
    FailingResource upstream;
    GlobalContext global(&upstream, 256);
    auto user_context = global.make_user_context(256);
    {
        auto memory = user_context->memory_resource();
        auto original = selection(memory, "Parent");
        original.query.comment("Last successful publication");
        auto publication = QueryPublication::create(*user_context, original);
        auto candidate = selection(memory, "Parent");
        String text(8192, 'x', memory);
        candidate.query.comment(text);
        bool failed = false;
        for (int attempt = 0; attempt < 128 && !failed; ++attempt) {
            upstream.fail = true;
            try {
                publication.publish(candidate);
            } catch (const std::bad_alloc&) {
                failed = true;
            }
            upstream.fail = false;
            if (!failed) {
                publication.publish(original);
            }
        }
        check(failed && publication.base_selection() == original,
              "Allocation failure preserves the last fully published selection");
    }
    user_context.reset();
    check(global.live_user_bytes() == 0, "Failed staging leaves no retained User blocks");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    lifetime_cases();
    failed_publication();
    std::cout << "Query publication kernel 8.2.0 passed\n";
}
