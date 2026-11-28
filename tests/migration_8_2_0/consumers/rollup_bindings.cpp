#include <cpp_native_metadata.hpp>
#if !defined(TEAQL_USE_MODULES)
#include <teaql/core/debug.hpp>
#include <teaql/core/request_debug.hpp>
#endif
#include <concepts>
#include <iostream>
#include <optional>
#include <tuple>
#include <utility>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

struct ProjectionMarker {};

template <class Source>
concept DefaultRollup = requires(Source& source) { source.rollUpToSchool(); };

template <class Source, class Parent>
concept TypedRollup =
    requires(Source& source, Parent parent) { source.rollUpToSchoolWith(std::move(parent)); };

static_assert(DefaultRollup<EnrollmentRequest<false>>);
static_assert(!DefaultRollup<EnrollmentRequest<true>>);
static_assert(TypedRollup<EnrollmentRequest<false>, SchoolRequest<false>>);
static_assert(TypedRollup<EnrollmentRequest<false, ProjectionMarker>,
                          SchoolRequest<false, ProjectionMarker>>);
static_assert(!TypedRollup<EnrollmentRequest<true>, SchoolRequest<false>>);
static_assert(!TypedRollup<EnrollmentRequest<false>, SchoolRequest<true>>);
static_assert(!TypedRollup<EnrollmentRequest<false>, AcademyRequest<false>>);
static_assert(!TypedRollup<EnrollmentRequest<false>, PlatformRequest<false>>);
static_assert(!TypedRollup<EnrollmentRequest<false>, SelectQuery>);
static_assert(!TypedRollup<EnrollmentRequest<false>, request::QuerySelection>);
static_assert(std::same_as<decltype(std::declval<EnrollmentRequest<false>&>().rollUpToSchool()),
                           SchoolRequest<false>>);
static_assert(std::same_as<decltype(std::declval<EnrollmentRequest<false>>().rollUpToSchool()),
                           SchoolRequest<false>>);
static_assert(std::same_as<decltype(std::declval<EnrollmentRequest<false>&>().rollUpToSchoolWith(
                               std::declval<SchoolRequest<false, ProjectionMarker>>())),
                           SchoolRequest<false, ProjectionMarker>>);

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void value_semantics(UserContext& user_context) {
    auto Q = user_context.queries<query_factory>();
    auto source = Q.enrollments().aggregateCount("rows");
    auto parent = source.rollUpToSchool();
    auto previous = source.selection();
    auto frozen = source;
    auto copied_parent = parent;
    copied_parent.limit(1);
    check(source.selection() == previous, "A generated parent copy detaches its live identity");
    parent.withRankIs(std::int32_t(2));
    check(source.selection() != previous && frozen.selection() == previous,
          "Generated parent modifiers publish while ordinary source copies stay frozen");
    auto marker = std::move(parent).returnType<ProjectionMarker>();
    auto moved_parent = source.rollUpToAlternateSchoolWith(std::move(marker));
    previous = source.selection();
    moved_parent.comment("A transferred typed parent");
    check(source.selection() != previous, "Typed roll-up preserves a moved parent's live identity");
    auto copied_rollup = source.rollUpToSchoolWith(moved_parent);
    previous = source.selection();
    moved_parent.limit(3);
    check(source.selection() != previous,
          "The original live target remains attached to the alternate relationship");
    auto after_original = source.selection();
    copied_rollup.limit(5);
    check(source.selection() != after_original,
          "A copied parent can establish a new independent publication identity");
    auto complete = std::move(frozen).intoQuery();
    check(complete.object_group_bys.size() == 1 && complete.predicate,
          "Generated consuming conversion materializes the frozen roll-up");
}

void allocation_domains() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto next_user_context = global.make_user_context();
    auto escaped = [&] {
        auto Q = user_context->queries<query_factory>();
        auto next_Q = next_user_context->queries<query_factory>();
        auto source = Q.enrollments().copyToGlobal(*user_context);
        auto parent = source.rollUpToSchool();
        check(parent.memory_resource() == global.memory_resource(),
              "The no-argument generated parent inherits the source allocation domain");
        auto previous = source.selection();
        bool rejected = false;
        try {
            (void)source.rollUpToSchoolWith(Q.schools());
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        check(rejected && source.selection() == previous,
              "User-to-Global roll-up requires an explicit destination copy");
        auto local = Q.enrollments();
        rejected = false;
        try {
            (void)local.rollUpToSchoolWith(next_Q.schools());
        } catch (const ReferenceError&) {
            rejected = true;
        }
        check(rejected, "Generated roll-up rejects a foreign UserContext identity");
        parent = source.rollUpToSchoolWith(Q.schools().copyToGlobal(*user_context));
        auto frozen = source;
        auto destination = source.copyTo(*next_user_context);
        return std::tuple(
            std::move(source), std::move(parent), std::move(frozen), std::move(destination));
    }();
    user_context.reset();
    bool expired = false;
    try {
        (void)std::get<0>(escaped).query();
    } catch (const ReferenceError&) {
        expired = true;
    }
    check(expired, "Global storage does not extend the generated wrapper's Context binding");
    {
        auto source = std::get<0>(escaped).rebindGlobal(*next_user_context);
        auto parent = std::get<1>(escaped).rebindGlobal(*next_user_context);
        auto frozen = std::get<2>(escaped).rebindGlobal(*next_user_context);
        auto previous = source.selection();
        parent.withRankIs(std::int32_t(3));
        check(source.selection() != previous && frozen.selection() == previous,
              "Explicit Global rebinding retains live targets and independent frozen copies");
        check(std::get<3>(escaped).memory_resource() == next_user_context->memory_resource(),
              "An explicit destination copy remains in its receiving UserContext");
    }
    next_user_context.reset();
    check(global.live_user_bytes() == 0, "Generated wrappers retain no closed User arena blocks");
}

class FailingResource : public std::pmr::memory_resource {
public:
    bool active = false;
    std::optional<std::size_t> refused_call;
    std::size_t calls = 0;
    std::size_t live_bytes = 0;

private:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (active && refused_call == calls++) {
            throw std::bad_alloc();
        }
        auto* result = std::pmr::new_delete_resource()->allocate(bytes, alignment);
        live_bytes += bytes;
        return result;
    }

    void do_deallocate(void* pointer, std::size_t bytes, std::size_t alignment) override {
        live_bytes -= bytes;
        std::pmr::new_delete_resource()->deallocate(pointer, bytes, alignment);
    }

    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

std::pair<std::size_t, bool> modifier_attempt(std::optional<std::size_t> refused_call) {
    FailingResource upstream;
    bool failed = false;
    {
        GlobalContext global(&upstream, 64);
        auto user_context = global.make_user_context(64);
        {
            auto Q = user_context->queries<query_factory>();
            auto source = Q.enrollments();
            auto parent = source.rollUpToSchool();
            String text(32768, 'x', user_context->memory_resource());
            auto child = Q.specialists().comment(text).limit(2);
            auto previous = source.selection();
            upstream.refused_call = refused_call;
            upstream.active = true;
            try {
                parent.selectAdvisorWith(child);
            } catch (const std::bad_alloc&) {
                failed = true;
            }
            upstream.active = false;
            if (failed) {
                check(
                    source.selection() == previous,
                    "A failed generated multi-step modifier preserves its last complete publication");
                parent.comment("Recovered after allocation refusal");
                check(source.selection() != previous,
                      "A later generated modifier can publish after allocation refusal");
            } else {
                auto serialized = debug_string(user_context->memory_resource(), source.selection());
                check(serialized.find("method: Some(\"selectAdvisorWith\")") != String::npos,
                      "A successful generated modifier publishes its native operation metadata");
            }
        }
        user_context.reset();
        check(global.live_user_bytes() == 0, "Failed adapters release all User blocks");
    }
    check(upstream.live_bytes == 0, "Every upstream block is returned after Context destruction");
    return {upstream.calls, failed};
}

void allocation_failures() {
    auto [allocations, failed] = modifier_attempt(std::nullopt);
    check(!failed && allocations > 0 && allocations < 128,
          "The calibration must reach a bounded set of real upstream allocation calls");
    for (std::size_t index = 0; index < allocations; ++index) {
        auto [calls, refused] = modifier_attempt(index);
        check(refused && calls == index + 1, "Exercise every modifier allocation refusal");
    }
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    value_semantics(*user_context);
    user_context.reset();
    check(global.live_user_bytes() == 0, "Value semantics leave no User arena blocks");
    allocation_domains();
    allocation_failures();
    std::cout << "Generated roll-up binding, allocation domains and publication failures passed\n";
}
