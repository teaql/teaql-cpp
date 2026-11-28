#include <cpp_native_metadata.hpp>
#include <iostream>
#include <limits>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void generated_native_workflow() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    ResearchAcademy* retained = nullptr;
    auto borrowed = [&] {
        setup(*user_context);
        auto Q = user_context->queries<query_factory>();
        auto creation = Q.researchAcademies()
                            .comment("Create an inherited generated entity")
                            .purpose("Qualify reserved identity and joined persistence");
        auto& entity = creation.newEntity(*user_context);
        const auto id = entity.id();
        check(id != 0 && entity.entity_key().symbols() == ResearchAcademy::symbols(),
              "Creation reserves an identity and retains the generated dictionary");
        entity.updateName("academy")
            .updateRank(17)
            .updateOptionalRank(std::nullopt)
            .updateAdvisorId(std::nullopt)
            .updatePayload(std::nullopt)
            .updateCampusCode("lab")
            .updateBudget(Decimal::parse("12.50").value());
        check(entity.changedRank()->try_i64() == 17 &&
                  E::researchAcademy(entity).getName().unwrap() == "academy",
              "Shared descriptors drive typed changes and explicit E reads");
        const auto& saved = require_value(
            AuditedSaveExt<ResearchAcademy>::save(
                std::move(entity).audit_as("Create the three-level school family"), *user_context)
                .wait());
        check(saved.id() == id && saved.version() > 0,
              "Generated audited creation commits all joined family members");

        auto list_request = Q.researchAcademies()
                                .selectPlatform()
                                .orderByIdAsc()
                                .comment("Load the created inherited entity and its root")
                                .purpose("Check typed generated list and relation execution");
        const auto& list = require_value(list_request.executeForList(*user_context).wait());
        check(list.data.size() == 1 && list.data[0].id() == id &&
                  E::researchAcademy(list.data[0]).getPlatform().getId().unwrap() == 1,
              "Generated list execution resolves Context-bound inherited relations");
        const auto& one = require_value(Q.researchAcademies()
                                            .withIdIs(id)
                                            .comment("Reload complete joined scalar state")
                                            .purpose("Check typed one execution")
                                            .executeForOne(*user_context)
                                            .wait());
        check(one && one->rank() == 17 && one->campusCode() == "lab" &&
                  one->budget() == Decimal::parse("12.50").value(),
              "Generated one execution hydrates inherited scalar carriers");
        const auto& handle = require_value(Q.researchAcademies()
                                               .withIdIs(id)
                                               .comment("Read the created row through a cursor")
                                               .purpose("Check generated stream execution")
                                               .executeForStream(*user_context)
                                               .wait());
        auto& stream = handle.get();
        auto* streamed = stream.wait_next();
        check(streamed && require_value(*streamed).id() == id && stream.wait_next() == nullptr,
              "Generated stream delivers the joined row and releases its cursor");

        auto& changed = user_context->make<ResearchAcademy>(*one);
        changed.updateRank(23);
        const auto& updated = require_value(
            AuditedSaveExt<ResearchAcademy>::save(
                std::move(changed).audit_as("Change one inherited business field"), *user_context)
                .wait());
        check(updated.rank() == 23 && updated.version() == one->version() + 1,
              "Joined updates retain the base optimistic version");
        auto& stale = user_context->make<ResearchAcademy>(*one);
        stale.updateRank(29);
        check(
            !AuditedSaveExt<ResearchAcademy>::save(
                 std::move(stale).audit_as("Reject a stale generated family update"), *user_context)
                 .wait(),
            "Generated Save rejects the stale version without overwriting storage");

        auto& invalid = user_context->make<ResearchAcademy>(updated);
        invalid.updateRank(std::int64_t{std::numeric_limits<std::int32_t>::max()} + 1);
        check(!AuditedSaveExt<ResearchAcademy>::save(
                   std::move(invalid).audit_as("Reject a modeled Integer outside its domain"),
                   *user_context)
                   .wait(),
              "Compiled integer32 metadata enforces the business scalar domain");
        const auto& after =
            require_value(Q.researchAcademies()
                              .withIdIs(id)
                              .comment("Check persisted state after rejected writes")
                              .purpose("Verify rejection leaves the current row intact")
                              .executeForOne(*user_context)
                              .wait());
        check(after && after->rank() == 23 && after->version() == updated.version(),
              "Rejected stale and out-of-range writes leave committed state intact");

        retained = &global.make<ResearchAcademy>(*after);
        return E::researchAcademy(*after).getName();
    }();
    user_context.reset();
    bool expired = false;
    try {
        (void)borrowed.unwrap();
    } catch (const ReferenceError&) {
        expired = true;
    }
    check(expired && E::researchAcademy(*retained).getName().unwrap() == "academy",
          "Actual Context deletion invalidates borrows while explicit Global copies survive");
    check(global.live_user_bytes() == 0, "Generated workflow releases all User arena blocks");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    generated_native_workflow();
    std::cout << "Generated native workflow 8.2.0 passed\n";
}
