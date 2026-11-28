#include "../../measurements/migration/2026_11_23_rust_8_2_0/m6_recovery_actions_examples.hpp"
#include <iostream>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;
namespace school_help = cpp_native_metadata::assist_workflows::school;
namespace academy_help = cpp_native_metadata::assist_workflows::academy;

void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

void initialize(School& entity) {
    entity.updateName("Recovery school")
        .updateRank(7)
        .updateOptionalRank(std::nullopt)
        .updateAdvisorId(std::nullopt)
        .updatePayload(std::nullopt);
}

void initialize(Academy& entity) {
    entity.updateName("Recovery academy")
        .updateRank(9)
        .updateOptionalRank(std::nullopt)
        .updateAdvisorId(std::nullopt)
        .updatePayload(std::nullopt)
        .updateCampusCode("NORTH");
}

const School& load_school(UserContext& user_context, std::uint64_t id, bool deleted = false) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.schools().withIdIs(id);
    if (deleted) {
        request.deletedRowsOnly();
    }
    const auto& entity = require_value(request.comment("Read complete School lifecycle state")
                                           .purpose("Verify the emitted recovery action")
                                           .executeForOne(user_context)
                                           .wait());
    check(entity.has_value(), "The expected School lifecycle row exists");
    return *entity;
}

const Academy& load_academy(UserContext& user_context, std::uint64_t id, bool deleted = false) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.academies().withIdIs(id);
    if (deleted) {
        request.deletedRowsOnly();
    }
    const auto& entity = require_value(request.comment("Read complete joined lifecycle state")
                                           .purpose("Verify recovery preserves declaring tables")
                                           .executeForOne(user_context)
                                           .wait());
    check(entity.has_value(), "The expected Academy lifecycle row exists");
    return *entity;
}

void ordinary_recovery(UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    check(school_help::erase(user_context, id), "The complete emitted delete action succeeds");
    check(load_school(user_context, id, true).version() == -2,
          "Deletion retains a tombstone and advances the original version once");
    const auto& hidden = require_value(Q.schools()
                                           .withIdIs(id)
                                           .comment("Check normal visibility after deletion")
                                           .purpose("Prove soft deletion hides the physical row")
                                           .executeForOne(user_context)
                                           .wait());
    check(!hidden, "Normal Q hides the tombstone");
    check(school_help::recover(user_context, id), "The complete emitted recovery action succeeds");
    const auto& restored = load_school(user_context, id);
    check(restored.version() == 3 && restored.name() == "Recovery school" && restored.rank() == 7,
          "Recovery without a dummy edit preserves loaded fields and advances one version");
    check(!school_help::recover(user_context, id) && !school_help::recover(user_context, 999999) &&
              !school_help::erase(user_context, 999999),
          "The emitted actions return false for missing and ineligible live rows");
}

void joined_recovery(UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    check(academy_help::erase(user_context, id), "The emitted inherited delete action succeeds");
    const auto& tombstone = load_academy(user_context, id, true);
    check(tombstone.version() == -2 && tombstone.campusCode() == "NORTH",
          "Joined soft deletion retains descendant scalar storage");
    const auto& partial =
        require_value(Q.academiesMinimal()
                          .withIdIs(id)
                          .deletedRowsOnly()
                          .comment("Read an intentionally incomplete tombstone")
                          .purpose("Verify recovery admission remains fail closed")
                          .executeForOne(user_context)
                          .wait());
    check(partial.has_value(), "The partial tombstone projection exists");
    auto& incomplete = user_context.make<Academy>(*partial);
    incomplete.markToRecover();
    check(incomplete.is_marked_as_recover(),
          "The generated runtime protocol retains recovery intent");
    auto& value_target = user_context.make<Academy>(incomplete);
    auto values = std::move(value_target).into_values();
    check(values.get("_is_recovered") && values.get("_is_recovered")->try_bool() == true,
          "The generated value protocol retains the same recovery intent");
    const auto& unscoped_result =
        AuditedSaveExt<Academy>::save(
            std::move(incomplete).audit_as("Reject recovery without loaded Context-root state"),
            user_context)
            .wait();
    check(!unscoped_result && unscoped_result.error().kind() == RuntimeError::Kind::Check &&
              load_academy(user_context, id, true).version() == -2,
          "The Context-root Checker rejects an ID-only recovery before complete-target admission");
    const auto& rejected =
        require_value(Q.academiesMinimal()
                          .selectPlatformId()
                          .withIdIs(id)
                          .deletedRowsOnly()
                          .comment("Load incomplete state with its Context-root ID")
                          .purpose("Verify generated full-load checking after root validation")
                          .executeForOne(user_context)
                          .wait());
    auto& incomplete_target = user_context.make<Academy>(*rejected);
    incomplete_target.markToRecover();
    const auto& incomplete_result =
        AuditedSaveExt<Academy>::save(
            std::move(incomplete_target).audit_as("Reject incomplete generated recovery"),
            user_context)
            .wait();
    if (!incomplete_result && incomplete_result.error().kind() != RuntimeError::Kind::Check) {
        std::cerr << "Incomplete recovery error kind="
                  << static_cast<int>(incomplete_result.error().kind()) << ": "
                  << incomplete_result.error().to_string(user_context.memory_resource()) << '\n';
    }
    check(!incomplete_result && incomplete_result.error().kind() == RuntimeError::Kind::Check &&
              load_academy(user_context, id, true).version() == -2,
          "Incomplete generated recovery fails before changing persisted lifecycle state");
    const auto& findings = incomplete_result.error().check_results();
    check(std::ranges::count_if(findings,
                                [](const CheckResult& finding) {
                                    return finding.rule == CheckRule::InvalidType;
                                }) == 6 &&
              std::ranges::count_if(findings,
                                    [](const CheckResult& finding) {
                                        return finding.rule == CheckRule::Required;
                                    }) == 3,
          "The real generated Checker preserves all full-load and required-field findings");

    auto& stale = user_context.make<Academy>(tombstone);
    check(academy_help::recover(user_context, id),
          "The complete emitted inherited recovery succeeds");
    const auto& restored = load_academy(user_context, id);
    check(restored.version() == 3 && restored.name() == "Recovery academy" &&
              restored.campusCode() == "NORTH" && load_school(user_context, id).version() == 3,
          "Parent and child views share the restored root version and declaring fields");
    stale.markToRecover();
    const auto& stale_result =
        AuditedSaveExt<Academy>::save(
            std::move(stale).audit_as("Reject an obsolete generated tombstone"), user_context)
            .wait();
    if (!stale_result && stale_result.error().kind() != RuntimeError::Kind::Graph) {
        std::cerr << "Stale recovery error: "
                  << stale_result.error().to_string(user_context.memory_resource()) << '\n';
    }
    check(!stale_result && stale_result.error().kind() == RuntimeError::Kind::Graph &&
              stale_result.error().to_string(user_context.memory_resource()) ==
                  "graph write error: Persisted record error: joined Academy mutation rejected: "
                  "missing row or optimistic-version conflict at school_data" &&
              load_academy(user_context, id).version() == 3,
          "A stale tombstone cannot recover the current live row");

    check(academy_help::erase(user_context, id), "Delete the joined row for recovery with edits");
    auto& edited = user_context.make<Academy>(load_academy(user_context, id, true));
    edited.updateName("Recovered name").updateCampusCode("WEST").markToRecover();
    const auto& saved = require_value(
        AuditedSaveExt<Academy>::save(
            std::move(edited).audit_as("Recover joined fields in one audited operation"),
            user_context)
            .wait());
    check(saved.version() == 5 && saved.name() == "Recovered name" && saved.campusCode() == "WEST",
          "Recovery and modeled edits across declaring tables use one root version transition");
    auto& live = user_context.make<Academy>(saved);
    live.markToRecover();
    const auto& live_result =
        AuditedSaveExt<Academy>::save(
            std::move(live).audit_as("Reject recovery intent on a live row"), user_context)
            .wait();
    check(!live_result && load_academy(user_context, id).version() == 5,
          "The generated marker cannot bypass the qualified live-row recovery guard");
}

void composition(UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<query_factory>();
    auto& parent = user_context.make<School>(load_school(user_context, id));
    parent.updateName("Parent with child");
    auto& child = Q.enrollments()
                      .comment("Create the explicitly composed child")
                      .purpose("Verify the current Update action's complete composition helper")
                      .newEntity(user_context);
    child.updateSchoolId(id).updateNote("First child");
    auto child_id = child.id();
    auto before = user_context.sql_logs().size();
    school_help::includeChildForUpdate(parent, child);
    child.updateNote("Final child");
    school_help::includeChildForUpdate(parent, child);
    check(user_context.sql_logs().size() == before,
          "The emitted composition helper checks and copies final intent without executing SQL");
    require_value(AuditedSaveExt<School>::save(
                      std::move(parent).audit_as("Save the root and final explicit child intent"),
                      user_context)
                      .wait());
    const auto& loaded = require_value(Q.enrollments()
                                           .withIdIs(child_id)
                                           .comment("Read the child saved through its root")
                                           .purpose("Verify explicit graph persistence")
                                           .executeForOne(user_context)
                                           .wait());
    check(loaded && loaded->schoolId() == id && loaded->note() == "Final child",
          "Re-including a changed child persists its final modeled values");

    auto& new_parent = Q.schools()
                           .comment("Create a new aggregate root")
                           .purpose("Verify the current Create action's composition helper")
                           .newEntity(user_context);
    initialize(new_parent);
    auto& new_child = Q.enrollments()
                          .comment("Create its related child")
                          .purpose("Verify child-local audit intent before one root Save")
                          .newEntity(user_context);
    new_child.updateSchoolId(new_parent.id()).updateNote("Local reason child");
    auto reasoned_child =
        std::move(new_child).audit_as("Authorize the explicit child addition").into_entity();
    auto reasoned_id = reasoned_child.id();
    school_help::includeChildForCreation(new_parent, reasoned_child);
    const auto& saved = require_value(
        AuditedSaveExt<School>::save(
            std::move(new_parent).audit_as("Create the root with its reasoned child"), user_context)
            .wait());
    const auto& created =
        require_value(Q.enrollments()
                          .withIdIs(reasoned_id)
                          .comment("Read the newly composed child")
                          .purpose("Verify child-local audit wrapping performs no separate Save")
                          .executeForOne(user_context)
                          .wait());
    check(saved.version() == 1 && created && created->schoolId() == saved.id() &&
              created->note() == "Local reason child",
          "The emitted Create composition helper delegates actual new-root graph persistence");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext global;
        auto expired = [&] {
            auto user_context = global.make_user_context();
            setup(*user_context);
            const auto& school = school_help::create(*user_context, [](School& entity) {
                initialize(entity);
            });
            const auto& academy = academy_help::create(*user_context, [](Academy& entity) {
                initialize(entity);
            });
            ordinary_recovery(*user_context, school.id());
            joined_recovery(*user_context, academy.id());
            composition(*user_context, school.id());
            return E::school(load_school(*user_context, school.id())).getName();
        }();
        bool rejected = false;
        try {
            (void)expired.unwrap();
        } catch (const ReferenceError&) {
            rejected = true;
        }
        check(rejected && global.live_user_bytes() == 0,
              "All generated action results expire and all User arena blocks are reclaimed");
        std::cout << "Generated recovery and composition actions 8.2.0 passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
