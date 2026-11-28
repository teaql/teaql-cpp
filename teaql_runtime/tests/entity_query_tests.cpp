#include "../../examples/generated/include/cpp_examples.hpp"
#include "../../tests/support/entity_graph_plan_fixture.hpp"
#include <teaql/runtime/entity_query.hpp>
#include <iostream>

using namespace teaql;
using cpp_examples::Product;
using ExampleExecutor = cpp_examples::DataServiceExecutor;
using Query = EntityQuery<Product, ExampleExecutor>;
using Purposed = EntityQuery<Product, ExampleExecutor, true>;

template <class Q>
concept ExecutableList =
    requires(Q& query, UserContext& user_context) { query.executeForList(user_context); };
template <class Q>
concept ExecutableOne =
    requires(Q& query, UserContext& user_context) { query.executeForOne(user_context); };
template <class Q>
concept ExecutableStream =
    requires(Q& query, UserContext& user_context) { query.executeForStream(user_context); };
static_assert(!ExecutableList<Query> && !ExecutableOne<Query> && !ExecutableStream<Query>);
static_assert(ExecutableList<Purposed> && ExecutableOne<Purposed> && ExecutableStream<Purposed>);
static_assert(!std::default_initializable<Query>);
static_assert(!std::default_initializable<Purposed>);
static_assert(requires(UserContext& user_context) {
    user_context.queries<cpp_examples::query_factory>().orderLines();
});

template <class Factories>
concept ContextFactories =
    requires(Factories& factory, UserContext& user_context) { factory.orderLines(user_context); };
static_assert(!ContextFactories<cpp_examples::query_factory>);

static void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

static void parent_metadata(UserContext& user_context) {
    auto r = user_context.memory_resource();
    auto& metadata = user_context.make<InMemoryMetadataStore>();
    EntityDescriptor descriptor(std::allocator_arg, Allocator(r), "Parent");
    descriptor.property("id", DataType::U64).id();
    descriptor.property("version", DataType::I64).version();
    descriptor.property("name", DataType::Text);
    metadata.register_entity(std::move(descriptor));
    user_context.set_metadata(user_context, metadata);
}

static void compact_list_trace_and_intent() {
    GlobalContext global;
    for (bool capture : {false, true}) {
        for (bool hinted : {false, true}) {
            auto user_context = global.make_user_context();
            parent_metadata(*user_context);
            auto r = user_context->memory_resource();
            user_context->set_sql_log_options(SqlLogOptions{.select = capture, .mutation = false});
            auto& executor = user_context->make<graph_plan_fixture::Executor>();
            executor.rows.emplace_back();
            executor.rows.back().emplace(String("id", r), Value(r, std::uint64_t{7}));
            auto& service = EntityDataService<graph_plan_fixture::Executor>::for_executor(
                *user_context, "Parent", *user_context, executor);
            SelectQuery query(std::allocator_arg, Allocator(r), "Parent");
            query.comment("Observe compact list").order_asc("id").limit(1);
            if (hinted) {
                query.optimize_for_continuous_page_fetch();
            }
            PurposedSelectQuery request(
                std::allocator_arg, Allocator(r), query, "Verify compact trace ownership");
            auto before = detail::clone_in(r, request.as_query().trace_chain);
            auto& result = service.fetch_smart_list(request).wait();
            if (!result) {
                throw std::runtime_error(result.error().to_string(r).c_str());
            }
            check(result && result.value().len() == 1 && executor.requests.size() == 1,
                  "plain and hinted SmartLists each use one provider call");
            const auto& physical = executor.requests.back();
            check((hinted ? physical.query.trace_chain == before
                          : physical.query.trace_chain.empty()) &&
                      physical.trace_chain.size() == (capture ? before.size() : 0) &&
                      physical.comment() == "Observe compact list" &&
                      physical.purpose() == "Verify compact trace ownership" &&
                      physical.capture_execution_metadata == capture,
                  "owned and borrowed request traces preserve independent validated intent");
            check(!before.empty() && request.as_query().trace_chain == before,
                  "execution does not clear the reusable query's original trace");
            executor.pending = true;
            auto& pending = service.fetch_smart_list(request);
            check(!pending.poll(), "compact list forwarding preserves suspension");
            pending.cancel();
            check(executor.cancelled == 1, "compact list cancellation reaches its provider once");
        }
    }
}

static void derived_outer_list_limit() {
    GlobalContext global;
    for (bool capture : {false, true}) {
        auto user_context = global.make_user_context();
        parent_metadata(*user_context);
        auto r = user_context->memory_resource();
        user_context->set_sql_log_options(SqlLogOptions{.select = capture, .mutation = false});
        auto& executor = user_context->make<graph_plan_fixture::Executor>();
        executor.rows.emplace_back();
        executor.rows.back().emplace(String("count", r), Value(r, std::uint64_t{3}));
        auto& service = EntityDataService<graph_plan_fixture::Executor>::for_executor(
            *user_context, "Parent", *user_context, executor);
        auto intent = QueryIntent::create(r, "Count parents", "Check derived outer limits");
        auto scope = QueryRequestScope::root(r, "Parent", intent.value());
        SelectQuery query(std::allocator_arg, Allocator(r), "Parent");
        query.comment("Count parents").hard_limit(7).limit(2).offset(1).with_request_scope(scope);
        PurposedSelectQuery request(
            std::allocator_arg, Allocator(r), query, "Check derived outer limits");
        request.for_exact_count("count");
        check(request.as_query().request_scope()->parent_request() && !request.as_query().slice,
              "a derived count retains its parent provenance and clears the caller page");
        auto& outer = service.fetch_all(request).wait();
        check(outer && outer.value().size() == 1 && executor.requests.size() == 1 &&
                  executor.requests.back().query.slice == Slice{.limit = 7, .offset = 0},
              "ordinary derived fetch_all materializes under the configured outer ceiling");
        check(!request.as_query().slice,
              "outer preparation does not change the reusable count description");
        auto& compact =
            detail::EntityDataServiceAccess::fetch_compact_all(service, request.as_query()).wait();
        check(compact && executor.requests.size() == 2 && !executor.requests.back().query.slice,
              "internal compact populations retain their unsliced contributing rows");
    }
}

template <class F>
static void rejects(F&& action, const char* message) {
    bool failed = false;
    try {
        action();
    } catch (const std::exception&) {
        failed = true;
    }
    check(failed, message);
}

static void seed(UserContext& user_context, std::string_view name) {
    auto& product = Query(user_context)
                        .comment("Construct query fixture")
                        .purpose("Seed product")
                        .newEntity(user_context);
    product.updateName(name);
    auto& result = AuditedSaveExt<Product>::save(std::move(product).audit_as("Seed query fixture"),
                                                 user_context);
    cpp_examples::require_value(result.wait());
}

struct CreationProduct : Product {
    using Product::Product;
    static constexpr std::string_view ID_SPACE_ENTITY_NAME = "raw_product";

    static Result<CreationProduct, EntityError> from_compact_row(Memory, CompactRow) {
        throw std::logic_error("Creation fixture must not decode a database row");
    }

    static Result<CreationProduct, EntityError>
    from_compact_row_with_context(Memory, CompactRow, AnyRef) {
        throw std::logic_error("Creation fixture must not decode a database row");
    }
};

class CreationIds final : public InternalIdGenerator {
public:
    using allocator_type = Allocator;
    unsigned mode;
    mutable Vector<String> calls;

    CreationIds(std::allocator_arg_t, Allocator allocator, unsigned value)
        : mode(value), calls(allocator.resource()) {}

    Result<std::uint64_t, RuntimeError> generate_id(Memory r,
                                                    std::string_view entity) const override {
        calls.emplace_back(entity);
        if (mode == 2) {
            return Result<std::uint64_t, RuntimeError>::err(
                r, RuntimeError::id_generation(r, "creation allocator failure"));
        }
        return Result<std::uint64_t, RuntimeError>::ok(r, mode == 1 ? 0 : 1000 + calls.size());
    }
};

static void creation_id_and_graph_binding() {
    GlobalContext global;
    for (unsigned mode = 0; mode != 3; ++mode) {
        for (unsigned graph = 0; graph != 3; ++graph) {
            auto user_context = global.make_user_context();
            {
                auto r = user_context->memory_resource();
                auto& ids = user_context->make<CreationIds>(mode);
                user_context->set_internal_id_generator(*user_context, ids);
                auto freeze = [&] {
                    EntityGraphBuilder builder(std::allocator_arg, Allocator(r));
                    builder.install(700, std::uint64_t{909});
                    check(static_cast<bool>(user_context->entity_runtime_state().freeze_graph(
                              std::move(builder))),
                          "creation graph installs exactly once");
                };
                if (graph == 1) {
                    freeze();
                }
                auto request = EntityQuery<CreationProduct, ExampleExecutor>(*user_context)
                                   .comment("Prepare new products")
                                   .purpose("Qualify creation allocation and graph binding");
                // Active 8.2.0 creation is fail-closed. The 0.1.0 checkpoint
                // retains the historical 5.0.6 permissive-creation test.
                if (mode == 0) {
                    auto& first = request.newEntity(*user_context);
                    if (graph == 2) {
                        freeze();
                    }
                    auto& second = request.newEntity(*user_context);
                    first.updateName("first");
                    check(first.id() == 1001 && second.id() == 1002 && first.is_new() &&
                              second.is_new(),
                          "successful ID reservations create distinct new entities");
                    check(first.is_field_loaded("id") && second.is_field_loaded("id") &&
                              first.is_field_loaded("name") && !second.is_field_loaded("name") &&
                              second.name().empty() && first.dirty_fields()->size() == 2 &&
                              second.dirty_fields()->size() == 1,
                          "each new entity retains independent load and mutation state");
                    for (const auto* entity : {&first, &second}) {
                        const auto* value =
                            entity->entity_runtime_state()->resolve_entity<std::uint64_t>(700);
                        check(graph == 0 ? value == nullptr : value && *value == 909,
                              "new entities observe the Context graph before and after creation");
                    }
                } else {
                    for (unsigned attempt = 0; attempt != 2; ++attempt) {
                        const auto issued = user_context->allocation_stats().issued_objects;
                        bool rejected = false;
                        try {
                            request.newEntity(*user_context);
                        } catch (const std::runtime_error& error) {
                            rejected = std::string_view(error.what()) ==
                                       "ENTITY_ID_RESERVATION_FAILED: cannot reserve identity for "
                                       "Product";
                        }
                        check(rejected && user_context->allocation_stats().issued_objects == issued,
                              "invalid reservations never allocate or stage an entity");
                        if (graph == 2 && attempt == 0) {
                            freeze();
                        }
                    }
                }
                check(ids.calls.size() == 2 && ids.calls[0] == "Product" &&
                          ids.calls[1] == "Product",
                      "ID allocation uses the canonical model identity before Context routing");
                auto foreign_user_context = global.make_user_context();
                rejects(
                    [&] {
                        request.newEntity(*foreign_user_context);
                    },
                    "creation refuses an execution Context different from its binding");
            }
            user_context.reset();
            check(global.live_user_bytes() == 0,
                  "creation state and allocator calls are reclaimed with the UserContext");
        }
    }
}

static Purposed product_request(UserContext& user_context) {
    return Query(user_context).orderAsc("id").comment("Read products").purpose("Inspect products");
}

static auto named_products(cpp_examples::ProductRequest<> request, std::string_view name) {
    return std::move(request).withNameIs(name);
}

static void construction_and_execution() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto executor_ref = cpp_examples::setup(*user_context);
    auto query = product_request(*user_context);
    auto copy = query;
    auto nested = [&] {
        auto child = Query(*user_context).whereEqual("name", "owned child description");
        return EntityQuery<cpp_examples::OrderLine, ExampleExecutor>(*user_context)
            .selectRelation("product", child);
    }();
    auto nested_copy = nested;
    nested = EntityQuery<cpp_examples::OrderLine, ExampleExecutor>(*user_context);
    const auto& relation = nested_copy.query().relations.front();
    check(relation.query && relation.query->memory_resource() == nested_copy.memory_resource() &&
              relation.query->predicate.has_value(),
          "nested selections own a snapshot after child wrapper destruction");
    seed(*user_context, "first");
    seed(*user_context, "second");
    std::string input_name = "first";
    auto processed = [&] {
        auto Q = user_context->queries<cpp_examples::query_factory>();
        return named_products(Q.products(), input_name);
    }();
    input_name = "second";
    auto executable = std::move(processed)
                          .comment("Read helper-processed products")
                          .purpose("Verify composed request ownership");
    const auto& processed_rows =
        cpp_examples::require_value(executable.executeForList(*user_context).wait());
    check(processed_rows.len() == 1 && processed_rows[0].name() == "first",
          "returned requests own text and survive the local factory and function wrappers");
    auto r = user_context->memory_resource();
    const auto& list = cpp_examples::require_value(query.executeForList(*user_context).wait());
    check(list.len() == 2 && list[0].name() == "first", "list order and size");
    auto limited = query;
    limited.offset(1).limit(1).selectRelation("deliberatelyUnknownRelation");
    check(
        cpp_examples::require_value(limited.executeForCount(*user_context).wait()) == 2,
        "count clears projection, ordering, slicing and relation selection before scalar execution");
    check(limited.query().slice == Slice{1, 1} && limited.query().relations.size() == 1,
          "count executes an independent snapshot without modifying a reusable description");
    check(cpp_examples::require_value(query.executeForExists(*user_context).wait()) &&
              !cpp_examples::require_value(Query(*user_context)
                                               .offset(9)
                                               .comment("inspect absent offset")
                                               .purpose("qualify existence")
                                               .executeForExists(*user_context)
                                               .wait()),
          "exists retains source offset and tests compact row presence");
    const auto& page =
        cpp_examples::require_value(query.executeForPage(*user_context, 1, 1).wait());
    check(page.len() == 1 && page[0].name() == "second" && page.total_count == 2,
          "page combines unsliced count and typed destination-owned list execution");
    check(page.aggregations.at(String("count", r)).try_u64() == 2,
          "page convenience publishes the current default list-count aggregation");
    const auto& zero_page =
        cpp_examples::require_value(query.executeForPage(*user_context, 0, 0).wait());
    check(zero_page.is_empty() && zero_page.total_count == 2,
          "zero-sized pages retain the actual unsliced count");
    auto named_page_query = query;
    named_page_query.countAs("business_total");
    const auto& named_page =
        cpp_examples::require_value(named_page_query.executeForPage(*user_context, 0, 1).wait());
    check(named_page.len() == 1 && named_page.total_count == 2 &&
              named_page.aggregations.at(String("business_total", r)).try_u64() == 2 &&
              !named_page.aggregations.contains("count"),
          "page convenience preserves the existing named count without adding a default alias");
    const auto& named_again =
        cpp_examples::require_value(named_page_query.executeForList(*user_context).wait());
    const auto& plain_again =
        cpp_examples::require_value(query.executeForList(*user_context).wait());
    check(named_again.len() == 2 && named_again.total_count == 2 &&
              named_again.aggregations.contains("business_total") && plain_again.len() == 2 &&
              !plain_again.total_count && plain_again.aggregations.empty(),
          "page execution leaves both named and ordinary reusable request options unchanged");
    auto* temporary_page = &product_request(*user_context).executeForPage(*user_context, 0, 1);
    check(cpp_examples::require_value(temporary_page->wait()).len() == 1,
          "page work owns its snapshot after the temporary builder and local composition expire");
    for (std::string_view alias : {"", "count", "business_total"}) {
        auto retained = query;
        retained.optimizePaginationWithIdSetConfig("empty_page_contract", 60, 100);
        if (!alias.empty()) {
            retained.countAs(alias);
        }
        for (auto slice : {Slice{.limit = 0, .offset = 0},
                           Slice{.limit = 2, .offset = 2},
                           Slice{.limit = 2, .offset = UINT64_MAX}}) {
            auto empty_query = retained;
            empty_query.pageOffset(slice.offset, *slice.limit);
            for (int repeat = 0; repeat < 2; ++repeat) {
                const auto& empty_page =
                    cpp_examples::require_value(empty_query.executeForList(*user_context).wait());
                check(empty_page.is_empty() && empty_page.total_count == 2,
                      "retained IDs prove empty pages without compiling an empty IN");
                if (!alias.empty()) {
                    check(empty_page.aggregations.at(String(alias, r)) ==
                              Value(r, std::uint64_t{2}),
                          "empty retained pages publish the requested exact count alias");
                }
                check(user_context->id_set_count() == 2 && empty_query.query().slice == slice,
                      "repeat and overflow pages retain count and reusable query geometry");
            }
        }
    }
    const auto& first = cpp_examples::require_value(query.executeForFirst(*user_context).wait());
    check(first && first->name() == "first", "first preserves the accepted one semantics");
    check(list.memory_resource() == r && list[0].name().get_allocator().resource() == r,
          "results allocate in executing context");
    const auto& one = cpp_examples::require_value(query.executeForOne(*user_context).wait());
    check(one && one->name() == "first", "one returns first of multiple matches");
    auto independent = query;
    independent.whereEqual("name", "absent");
    check(cpp_examples::require_value(independent.executeForList(*user_context).wait()).len() ==
                  0 &&
              cpp_examples::require_value(query.executeForList(*user_context).wait()).len() == 2,
          "copying a mutable query creates independent Context-owned state");
    check(!query.query().slice, "one does not mutate reusable query");
    const auto& empty = cpp_examples::require_value(Query(*user_context)
                                                        .whereEqual("name", "absent")
                                                        .purpose("Missing product")
                                                        .comment("No match")
                                                        .executeForOne(*user_context)
                                                        .wait());
    check(!empty, "one returns none for zero matches");
    // The operation must own a complete destination copy before the builder dies.
    auto* operation = &product_request(*user_context).executeForList(*user_context);
    check(cpp_examples::require_value(operation->wait()).len() == 2,
          "operation survives query builder destruction");
    auto other_context = global.make_user_context();
    cpp_examples::setup(*other_context);
    rejects(
        [&] {
            copy.executeForList(*other_context);
        },
        "execution requires bound Context");
    auto destination_copy = copy.copyTo(*other_context);
    check(destination_copy.memory_resource() == other_context->memory_resource() &&
              cpp_examples::require_value(destination_copy.executeForList(*other_context).wait())
                      .len() == 0,
          "explicit destination copy executes in its new Context");
    auto foreign_child = Query(*other_context);
    rejects(
        [&] {
            nested_copy.selectRelation("product", foreign_child);
        },
        "cross-Context composition rejected");
    auto compatible_child = foreign_child.copyTo(*user_context);
    nested_copy.selectRelation("product", compatible_child);
    Query staged(*user_context);
    staged.comment("Base comment");
    auto purposed = staged.purpose("Execute a copy");
    staged.whereEqual("name", "absent");
    check(cpp_examples::require_value(purposed.executeForList(*user_context).wait()).len() == 2,
          "purpose on an lvalue takes an independent snapshot");
    auto moved = std::move(copy);
    rejects(
        [&] {
            copy.query();
        },
        "moved-from descriptions fail clearly");
    check(cpp_examples::require_value(moved.executeForList(*user_context).wait()).len() == 2,
          "moving retains description storage");
    auto missing_context = global.make_user_context();
    const auto& missing_result =
        product_request(*missing_context).executeForList(*missing_context).wait();
    check(!missing_result &&
              missing_result.error().kind() ==
                  DataServiceError<ExampleExecutor::Error>::Kind::Runtime &&
              missing_result.error().runtime_error().kind() == RuntimeError::Kind::Graph &&
              missing_result.error().runtime_error().message() ==
                  "missing entity data service for entity: Product",
          "missing setup returns the source-shaped Graph error through its operation");
    rejects(
        [&] {
            Query(*user_context).purpose("Intent").executeForOne(*user_context);
        },
        "missing comment rejected");
    rejects(
        [&] {
            Query(*user_context).comment("Comment").purpose("　\t").executeForStream(*user_context);
        },
        "Unicode blank intent rejected");
    auto& executor = user_context->get(executor_ref);
    auto* descriptor = executor.schema_provider.get_entity("Product");
    auto& compiled = user_context->make<CompiledQuery>(
        executor.dialect.compile_select(r, *descriptor, query.query()));
    auto& cursor = executor.transport.stream_sql(r, std::move(compiled), 1);
    check(cursor.wait_next() != nullptr, "hold SQLite lease");
    auto& pending = query.executeForOne(*user_context);
    check(!pending.poll(), "one forwards pending child state");
    pending.cancel();
    cursor.cancel();
    check(cpp_examples::require_value(query.executeForOne(*user_context).wait()).has_value(),
          "one cancellation releases work and permits reuse");
}

static void sqlite_stream_lifecycle() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    cpp_examples::setup(*user_context);
    seed(*user_context, "first");
    seed(*user_context, "second");
    auto r = user_context->memory_resource();
    auto query = product_request(*user_context).stream(1);
    const auto& handle = cpp_examples::require_value(query.executeForStream(*user_context).wait());
    auto& stream = handle.get();
    auto* first = stream.wait_next();
    check(first && *first && first->value().name() == "first", "first stream entity");
    check(first->value().memory_resource() == r, "stream entity belongs to context");
    auto* second = stream.wait_next();
    check(second && *second && second->value().name() == "second", "second stream entity");
    check(!stream.wait_next(), "stream reaches EOF");
    check(first->value().name() == "first", "delivered items remain valid after next and EOF");
    const auto& early_handle = cpp_examples::require_value(
        product_request(*user_context).stream(1).executeForStream(*user_context).wait());
    auto& early = early_handle.get();
    check(early.wait_next() != nullptr, "early cancellation begins cursor");
    early.cancel();
    check(cpp_examples::require_value(
              product_request(*user_context).executeForOne(*user_context).wait())
              .has_value(),
          "stream cancellation releases SQLite connection");
    auto relations = product_request(*user_context).selectRelation("unknown");
    const auto& unsupported = relations.executeForStream(*user_context).wait();
    check(bool(unsupported), "generated stream opens before service shape validation");
    auto& unsupported_stream = unsupported.value().get();
    auto* shape_error = unsupported_stream.wait_next();
    check(shape_error && !*shape_error &&
              shape_error->error().to_string(r).find(
                  "streaming relation or aggregate enhancement") != String::npos,
          "unsupported stream shape yields its source error as the first item");
    check(!unsupported_stream.wait_next(), "unsupported stream shape ends after one error");
    const auto& active = cpp_examples::require_value(
        product_request(*user_context).stream(1).executeForStream(*user_context).wait());
    check(active.get().wait_next() != nullptr, "active cursor at close");
    auto stream_identity =
        user_context->make_ref<TypedEntityQueryStream<Product, ExampleExecutor::Error>>(active);
    user_context->close();
    rejects(
        [&] {
            user_context->get(stream_identity);
        },
        "stream handle expires at close");
    user_context.reset();
    check(global.live_user_bytes() == 0, "closing joins cursors and reclaims context blocks");
}

static void deferred_stream_lookup() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& opening = product_request(*user_context).stream(1).executeForStream(*user_context);
    const auto& opened = opening.wait();
    check(bool(opened), "missing repository lookup is deferred until stream polling");
    auto result = opening.take_result();
    auto retained = std::move(result).value();
    auto& stream = retained.get();
    auto* item = stream.wait_next();
    check(item && !*item &&
              item->error().to_string(user_context->memory_resource()) ==
                  "graph write error: missing entity data service for entity: Product",
          "missing repository yields the original generated Graph error");
    check(!stream.wait_next(), "missing repository yields one error and then EOF");
    user_context.reset();
    bool closed = false;
    try {
        (void)retained.get();
    } catch (const ReferenceError& error) {
        closed = error.kind() == ReferenceError::Kind::Closed;
    }
    check(closed && global.live_user_bytes() == 0,
          "checked stream does not retain a deleted UserContext");

    auto next_user_context = global.make_user_context();
    auto& before_assembly =
        product_request(*next_user_context).stream(1).executeForStream(*next_user_context);
    const auto& before_assembly_result = before_assembly.wait();
    check(bool(before_assembly_result), "stream opening needs no installed repository");
    cpp_examples::setup(*next_user_context);
    seed(*next_user_context, "assembled later");
    auto& assembled_stream = before_assembly_result.value().get();
    auto* loaded = assembled_stream.wait_next();
    check(loaded && *loaded && loaded->value().name() == "assembled later",
          "first poll resolves the then-current trusted Context repository");
    check(!assembled_stream.wait_next(), "late assembly stream finishes normally");
    next_user_context.reset();
    check(global.live_user_bytes() == 0, "late runtime assembly preserves Context ownership");
}

static void deferred_sqlite_stream_cleanup() {
    enum class Stage { Unpolled, CancelOpening, Opened, CancelStream, First, End, Pending, Resume };
    using Handle = TypedEntityQueryStream<Product, ExampleExecutor::Error>;
    for (auto stage : {Stage::Unpolled,
                       Stage::CancelOpening,
                       Stage::Opened,
                       Stage::CancelStream,
                       Stage::First,
                       Stage::End,
                       Stage::Pending,
                       Stage::Resume}) {
        GlobalContext global;
        auto user_context = global.make_user_context();
        auto executor_ref = cpp_examples::setup(*user_context);
        seed(*user_context, "first");
        seed(*user_context, "second");
        auto r = user_context->memory_resource();
        auto& executor = user_context->get(executor_ref);
        auto request = product_request(*user_context).stream(1);
        AsyncStream<Result<StreamChunk, MutationExecutorError>>* held = nullptr;
        if (stage == Stage::Pending || stage == Stage::Resume) {
            auto* descriptor = executor.schema_provider.get_entity("Product");
            auto compiled = executor.dialect.compile_select(r, *descriptor, request.query());
            held = &executor.transport.stream_sql(r, std::move(compiled), 1);
            auto* first = held->wait_next();
            check(first && *first, "hold a real SQLite cursor lease");
        }
        auto cached_before_open = executor.transport.connection().cached_statement_count();
        auto& opening = request.executeForStream(*user_context);
        // The operation owns its execution snapshot before a caller can reuse Q.
        request.limit(0);
        std::optional<Handle> retained;
        if (stage == Stage::CancelOpening) {
            opening.cancel();
        } else if (stage != Stage::Unpolled) {
            check(bool(opening.wait()), "deferred opening returns without acquiring a SQL lease");
            auto result = opening.take_result();
            retained.emplace(std::move(result).value());
            check(executor.transport.connection().cached_statement_count() == cached_before_open,
                  "stream opening does not prepare a cached SQL statement");
            auto& stream = retained->get();
            if (stage == Stage::CancelStream) {
                stream.cancel();
            } else if (stage != Stage::Opened) {
                if (held) {
                    auto next = stream.poll_next();
                    check(next.kind == decltype(next)::Kind::Pending,
                          "generated stream forwards a real provider lease suspension");
                    if (stage == Stage::Resume) {
                        held->cancel();
                        auto* first = stream.wait_next();
                        check(first && *first && first->value().name() == "first",
                              "releasing the lease wakes the complete deferred chain");
                        stream.cancel();
                    }
                } else {
                    auto* first = stream.wait_next();
                    check(first && *first && first->value().name() == "first",
                          "execution snapshot survives later builder modification");
                    if (stage == Stage::End) {
                        auto* second = stream.wait_next();
                        check(second && *second && second->value().name() == "second" &&
                                  !stream.wait_next(),
                              "deferred stream reads every row and reaches EOF");
                    }
                }
            }
            if (stage == Stage::CancelStream || stage == Stage::End || stage == Stage::Resume) {
                const auto& reused =
                    product_request(*user_context).executeForList(*user_context).wait();
                check(reused && reused.value().data.size() == 2,
                      "terminal stream cleanup releases the connection for reuse");
            }
        }
        user_context.reset();
        if (retained) {
            bool closed = false;
            try {
                (void)retained->get();
            } catch (const ReferenceError& error) {
                closed = error.kind() == ReferenceError::Kind::Closed;
            }
            check(closed, "retained stream rejects access after actual Context deletion");
        }
        check(global.live_user_bytes() == 0,
              "unpolled, opened, partial and pending streams release every Context block");
    }
}

// Exercise pending, empty chunks, item errors and decoder failures independently
// of SQLite's immediate native cursor implementation.
struct Chunks {
    using allocator_type = Allocator;
    using Item = Result<StreamChunk, DataServiceError<String>>;
    Memory resource;
    unsigned& closes;
    bool malformed, failure, pending = true, closed = false;
    unsigned index = 0;

    Chunks(std::allocator_arg_t, Allocator a, unsigned& closes, bool malformed, bool failure)
        : resource(a.resource()), closes(closes), malformed(malformed), failure(failure) {}

    std::optional<std::optional<Item>> poll_next(WakeSignal& wake) {
        if (pending) {
            pending = false;
            wake.notify();
            return {};
        }
        if (index == 2) {
            return std::optional<Item>{};
        }
        auto current = index++;
        if (current == 1 && failure) {
            return std::optional<Item>(Item::err(
                resource,
                DataServiceError<String>::executor(resource, String("cursor failure", resource))));
        }
        StreamChunk chunk(std::allocator_arg, Allocator(resource), current, current == 1);
        if (current == 1) {
            chunk.rows.emplace_back();
            chunk.rows.back().insert("id",
                                     malformed ? Value(resource, "invalid identity")
                                               : Value(resource, std::uint64_t(1)));
            chunk.rows.back().insert("version", Value(resource, std::int64_t(1)));
            chunk.rows.back().insert("name", Value(resource, "decoded"));
        }
        return std::optional<Item>(Item::ok(resource, std::move(chunk)));
    }

    void finish_and_wait() noexcept {
        close();
    }

    void cancel_and_wait() noexcept {
        close();
    }

    void close() noexcept {
        if (!closed) {
            closed = true;
            ++closes;
        }
    }
};

static void stream_mapping_errors() {
    for (unsigned mode = 0; mode < 3; ++mode) {
        GlobalContext global;
        auto user_context = global.make_user_context();
        auto r = user_context->memory_resource();
        unsigned closes = 0;
        using ChunkResult = Result<StreamChunk, DataServiceError<String>>;
        auto& source = make_stream<ChunkResult, Chunks>(r, closes, mode == 1, mode == 2);
        EntityQueryStream<String> handle(
            std::allocator_arg, Allocator(r), source, detail::resource_arena(r));
        auto& mapped = make_stream<Result<Product, DataServiceError<String>>,
                                   detail::TypedEntityStreamItems<Product, String>>(r, handle);
        auto ticket = mapped.wake_signal().ticket();
        check(mapped.poll_next().kind ==
                  StreamPoll<Result<Product, DataServiceError<String>>>::Kind::Pending,
              "stream forwards pending and wake");
        check(mapped.wake_signal().ticket() != ticket,
              "source notifications wake the typed stream");
        auto* item = mapped.wait_next();
        check(item != nullptr, "empty chunk is skipped");
        if (mode == 0) {
            check(*item && item->value().name() == "decoded", "compact row decodes into entity");
        } else {
            check(!*item && item->error().kind() ==
                                (mode == 1 ? DataServiceError<String>::Kind::Entity
                                           : DataServiceError<String>::Kind::Executor),
                  "stream preserves decoder versus executor errors");
        }
        check(!mapped.wait_next() && closes == 1, "terminal errors and EOF close source once");
        user_context->close();
        check(closes == 1, "close does not repeat resource cleanup");
    }
}

static void trusted_query_metadata_observation() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto original = cpp_examples::setup(*user_context);
    seed(*user_context, "observed");
    auto r = user_context->memory_resource();
    using Inner = SqlDataServiceExecutor<MutationExecutorError, SqliteMutationExecutor>;
    using Current = GeneratedServiceRuntimeExecutor<Inner, true>;
    using Callback = Current::QueryMetadataObserver;
    auto& legacy = user_context->get(original);
    auto& base = user_context->make<Current>(
        legacy.dialect, legacy.transport, legacy.schema_provider, legacy.state);
    auto request = [&](bool capture = false) {
        SelectQuery query(std::allocator_arg, Allocator(r), "Product");
        query.project("id").comment("Inspect trusted metadata");
        query.purpose_text.emplace("Verify observer ownership and diagnostic independence", r);
        return std::move(QueryRequest::from_query(r, query, false, capture)).value();
    };
    int first_calls = 0, second_calls = 0, global_calls = 0;
    bool saw_sql = false, cancelled = false;
    Callback first(std::allocator_arg, Allocator(r), [&](const ExecutionMetadata& metadata) {
        ++first_calls;
        saw_sql = saw_sql || metadata.parameterized_query.has_value();
        cancelled =
            cancelled || metadata.sql_log.execution_outcome == SqlExecutionOutcome::Cancelled;
    });
    auto& observed = user_context->make<Current>(base.with_query_metadata_observer(first));
    check(base.query(r, request()).wait() && first_calls == 0,
          "configuring a copy leaves the original executor unobserved");
    check(observed.query(r, request()).wait() && first_calls == 1 && !saw_sql,
          "non-diagnostic queries notify with the original minimal metadata");
    check(observed.query(r, request(true)).wait() && first_calls == 2 && saw_sql,
          "explicit metadata capture provides the actual statement to the observer");
    Callback second(std::allocator_arg, Allocator(r), [&](const ExecutionMetadata&) {
        ++second_calls;
        throw std::runtime_error("expected trusted callback failure");
    });
    auto& replacement = user_context->make<Current>(observed.with_query_metadata_observer(second));
    check(replacement.query(r, request()).wait() && second_calls == 1 && first_calls == 2,
          "a throwing replacement callback is isolated in the configured clone");
    check(observed.query(r, request()).wait() && first_calls == 3 && second_calls == 1,
          "the preceding configured executor keeps its own callback choice");
    Callback global_callback(
        std::allocator_arg, Allocator(global.memory_resource()), [&](const ExecutionMetadata&) {
            ++global_calls;
        });
    auto& global_observed =
        user_context->make<Current>(base.with_query_metadata_observer(global_callback));
    check(global_observed.query(r, request()).wait() && global_calls == 1,
          "a User executor may borrow callback state from its Global parent");
    auto sibling = global.make_user_context();
    Callback foreign(
        std::allocator_arg, Allocator(sibling->memory_resource()), [](const ExecutionMetadata&) {});
    bool rejected = false;
    try {
        (void)base.with_query_metadata_observer(foreign);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected, "callback retention from a sibling Context requires an explicit copy");
    rejected = false;
    try {
        (void)sibling->make<Current>(observed);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected, "an executor copy cannot retain another User Context's callback");
    Callback copied(std::allocator_arg, Allocator(r), foreign);
    auto& copied_observed = user_context->make<Current>(base.with_query_metadata_observer(copied));
    check(static_cast<bool>(copied_observed.query(r, request()).wait()),
          "an explicitly copied relocatable callback belongs to its destination Context");
    sibling.reset();
    auto& stream = observed.query_stream(r, request(true), 1);
    auto* chunk = stream.wait_next();
    check(chunk && *chunk, "the actual SQLite stream opens before Context cancellation");
    auto before_cancel = first_calls;
    user_context->close();
    check(first_calls == before_cancel + 1 && cancelled && global.live_user_bytes() == 0,
          "Context close delivers cancellation metadata before reclaiming all callback state");
}

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        compact_list_trace_and_intent();
        derived_outer_list_limit();
        creation_id_and_graph_binding();
        construction_and_execution();
        sqlite_stream_lifecycle();
        deferred_stream_lookup();
        deferred_sqlite_stream_cleanup();
        stream_mapping_errors();
        trusted_query_metadata_observation();
    } catch (...) {
        std::pmr::set_default_resource(previous);
        throw;
    }
    std::pmr::set_default_resource(previous);
    std::cout << "Runtime query list, one and stream contracts passed\n";
}
