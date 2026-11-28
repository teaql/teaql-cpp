#include <cpp_native_metadata.hpp>
#include <iostream>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

bool passed = true;

void check(bool condition, const char* message) {
    if (!condition) {
        passed = false;
        std::cerr << message << '\n';
    }
}

template <class Call>
bool domain_rejected(Call&& call) {
    try {
        std::forward<Call>(call)();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

void workflow() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto next_user_context = global.make_user_context();
    module(*user_context).apply_to(*user_context);
    module(*next_user_context).apply_to(*next_user_context);
    auto escaped = [&] {
        auto Q = user_context->queries<query_factory>();
        auto source =
            Q.schools().withNameContaining("domain-qualified").copyToGlobal(*user_context);
        auto copy = source;
        check(copy.memory_resource() == global.memory_resource(),
              "A copied Global request keeps its allocation domain");
        auto assigned = Q.schools();
        assigned = source;
        check(assigned.memory_resource() == global.memory_resource(),
              "Copy assignment preserves the selected source domain");
        auto marker = source.returnType<int>();
        check(marker.memory_resource() == global.memory_resource(),
              "Lvalue return-marker adaptation preserves Global allocation");
        auto purposed = source.purpose("Keep the request's selected allocation domain");
        check(purposed.memory_resource() == global.memory_resource(),
              "Lvalue purpose staging preserves Global allocation");
        auto moved_marker = std::move(source.copyToGlobal(*user_context)).returnType<int>();
        check(moved_marker.memory_resource() == global.memory_resource(),
              "Rvalue return-marker adaptation preserves Global allocation");
        auto moved_purpose =
            source.copyToGlobal(*user_context).purpose("Move a globally allocated request");
        check(moved_purpose.memory_resource() == global.memory_resource(),
              "Rvalue purpose staging preserves Global allocation");
        auto local = Q.schools();
        auto local_copy = local;
        check(local_copy.memory_resource() == user_context->memory_resource(),
              "Ordinary User request copies remain in User memory");
        check(domain_rejected([&] {
                  local.matchingIdsOf(source);
              }),
              "Direct User/Global membership requires an explicit destination copy");
        auto global_child =
            Q.academies().withCampusCodeIs("domain-qualified").copyToGlobal(*user_context);
        const std::array family{SchoolMatchingRequest(global_child)};
        check(domain_rejected([&] {
                  local.matchingAnyOf(family);
              }),
              "A typed family wrapper cannot erase a Global source domain");
        auto global_parent = Q.schools().copyToGlobal(*user_context);
        bool global_family_accepted = true;
        try {
            global_parent.matchingAnyOf(family);
        } catch (const std::invalid_argument&) {
            global_family_accepted = false;
        }
        check(global_family_accepted, "Same-domain Global family composition remains valid");
        auto explicit_child = global_child.copyTo(*user_context);
        const std::array local_family{SchoolMatchingRequest(explicit_child)};
        local.matchingAnyOf(local_family);
        auto destination_copy = source.copyTo(*next_user_context);
        check(destination_copy.memory_resource() == next_user_context->memory_resource(),
              "Explicit destination copies select the receiving User domain");
        copy.comment("Independent copy");
        check(!source.query().comment_text, "Copies retain independent request state");
        return std::tuple(std::move(source),
                          std::move(copy),
                          std::move(marker),
                          std::move(purposed),
                          std::move(destination_copy));
    }();
    user_context.reset();
    bool expired = false;
    try {
        (void)std::get<0>(escaped).query();
    } catch (const ReferenceError&) {
        expired = true;
    }
    check(expired, "A Global payload does not extend its User Context binding");
    auto rebound = std::get<0>(escaped).rebindGlobal(*next_user_context);
    check(rebound.memory_resource() == global.memory_resource(),
          "Explicit Global rebinding survives original Context deletion");
    check(std::get<4>(escaped).memory_resource() == next_user_context->memory_resource(),
          "An explicit User copy survives source deletion");
    auto rebind_copy = [&](const auto& query) {
        try {
            return query.rebindGlobal(*next_user_context).memory_resource() ==
                   global.memory_resource();
        } catch (const ReferenceError&) {
            return false;
        }
    };
    check(rebind_copy(std::get<1>(escaped)),
          "A Global ordinary copy remains explicitly rebindable after deletion");
    check(rebind_copy(std::get<2>(escaped)),
          "A Global marker copy remains explicitly rebindable after deletion");
    check(rebind_copy(std::get<3>(escaped)),
          "A Global purpose copy remains explicitly rebindable after deletion");
    next_user_context.reset();
    check(global.live_user_bytes() == 0, "Both Contexts reclaim all User blocks");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    workflow();
    if (!passed) {
        throw std::runtime_error("Query allocation domain checks failed");
    }
    std::cout << "Query allocation domains 8.2.0 passed\n";
}
