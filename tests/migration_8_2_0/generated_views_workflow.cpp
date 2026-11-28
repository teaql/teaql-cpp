#include <cpp_native_metadata.hpp>
#include <iostream>
#include <sqlite3.h>
#include <tuple>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void readonly_persistence() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    {
        auto executor = setup(*user_context);
        auto* database = user_context->get(executor).transport.connection().native_handle();
        check(
            sqlite3_exec(
                database,
                "INSERT INTO school_data(id,platform,name,rank,optional_rank,payload,advisor,version) "
                "VALUES(21,1,'academy',2,NULL,NULL,NULL,1);"
                "INSERT INTO academy_data(id,campus_code) VALUES(21,'lab');",
                nullptr,
                nullptr,
                nullptr) == SQLITE_OK,
            "Seed a real joined child for readonly parent admission");
        auto Q = user_context->queries<query_factory>();
        const auto& parent = require_value(
            Q.schools()
                .withIdIs(std::uint64_t(21))
                .comment("Load a parent-typed readonly child")
                .purpose("Keep presentation identity separate from the mutation owner")
                .executeForOne(*user_context)
                .wait());
        check(parent && parent->runtimeType() == "Academy" && !parent->hasDynamicProperty("_type_"),
              "The parent keeps its static model while reporting the admitted child");
        auto& attempted = user_context->make<School>(*parent);
        attempted.updateName("Parent edited academy");
        const auto& parent_saved =
            require_value(AuditedSaveExt<School>::save(
                              std::move(attempted).audit_as(
                                  "Edit a shared field through its declared School owner"),
                              *user_context)
                              .wait());
        check(
            parent_saved.name() == "Parent edited academy" && parent_saved.version() == 2 &&
                parent_saved.runtimeType() == "Academy",
            "A readonly type hint preserves parent-owned business writes and presentation identity");
        const auto& after = require_value(
            Q.schools()
                .withIdIs(std::uint64_t(21))
                .comment("Verify the shared parent write reached storage")
                .purpose("Keep declared write ownership separate from the subtype hint")
                .executeForOne(*user_context)
                .wait());
        check(after && after->name() == "Parent edited academy" && after->version() == 2 &&
                  after->runtimeType() == "Academy",
              "The parent-owned write preserves actual joined storage and subtype identity");
        const auto& child =
            require_value(Q.academies()
                              .withIdIs(std::uint64_t(21))
                              .comment("Load the authoritative concrete child")
                              .purpose("Use its declared mutation owner for a legitimate change")
                              .executeForOne(*user_context)
                              .wait());
        check(child && child->runtimeType() == "Academy", "Concrete child identity remains usable");
        auto& changed = user_context->make<Academy>(*child);
        changed.updateCampusCode("changed");
        const auto& saved = require_value(
            AuditedSaveExt<Academy>::save(
                std::move(changed).audit_as("Update the concrete child's campus code"),
                *user_context)
                .wait());
        check(saved.id() == 21 && saved.campusCode() == "changed" && saved.version() == 3,
              "The concrete child still executes the governed joined update");
    }
    user_context.reset();
    check(global.live_user_bytes() == 0, "The SQLite view workflow returns all User blocks");
}

void view_lifetimes() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto next_user_context = global.make_user_context();
    auto escaped = [&] {
        auto memory = user_context->memory_resource();
        Record fields(memory);
        fields.emplace(String("id", memory), Value(memory, std::uint64_t(7)));
        fields.emplace(String("name", memory), Value(memory, "Retained readonly view"));
        fields.emplace(String("_type_", memory), Value(memory, "Academy"));
        auto decoded = School::from_compact_row(
            memory, CompactRow(std::allocator_arg, Allocator(memory), std::move(fields)));
        check(bool(decoded), "The explicit readonly view decodes");
        auto scoped = user_context->make_ref<School>(std::move(decoded).value());
        auto& entity = user_context->get(scoped);
        auto retained = user_context->make_global<School>(entity);
        auto destination = next_user_context->make_ref<School>(entity);
        check(user_context->get(retained).memory_resource() == global.memory_resource(),
              "Global retention is requested through the UserContext proxy");
        return std::tuple(E::school(entity).getName(), retained, destination, scoped);
    }();
    user_context.reset();
    bool expired = false;
    try {
        (void)std::get<0>(escaped).unwrap();
    } catch (const ReferenceError&) {
        expired = true;
    }
    check(expired, "The actual deleted Context invalidates its original expression borrow");
    expired = false;
    try {
        (void)next_user_context->get(std::get<3>(escaped));
    } catch (const ReferenceError&) {
        expired = true;
    }
    check(expired, "A new Context cannot revive the old User allocation identity");
    expired = false;
    try {
        (void)next_user_context->get(std::get<1>(escaped));
    } catch (const ReferenceError& error) {
        expired = error.kind() == ReferenceError::Kind::Closed;
    }
    check(expired, "A Global reference retains its closed access binding until explicitly rebound");
    {
        auto rebound = next_user_context->rebind_global(std::get<1>(escaped));
        auto& retained = next_user_context->get(rebound);
        auto& destination = next_user_context->get(std::get<2>(escaped));
        check(retained.runtimeType() == "Academy" && destination.runtimeType() == "Academy",
              "Explicit destination copies retain the admitted immutable subtype");
        check(E::school(retained).getName().unwrap() == "Retained readonly view" &&
                  E::school(destination).getName().unwrap() == "Retained readonly view",
              "Nested native values survive only in their explicitly selected destinations");
        check(!retained.hasDynamicProperty("_type_") && !destination.hasDynamicProperty("_type_"),
              "Retention does not convert the hint back into an ordinary dynamic property");
        School presentation(
            std::allocator_arg, Allocator(next_user_context->memory_resource()), retained);
        auto json = std::move(presentation).into_json(next_user_context->memory_resource());
        const auto& object = std::get<Json::Object>(json.data);
        auto type = object.find("_type_");
        check(type != object.end() && std::get<String>(type->second.data) == "Academy",
              "Retained readonly JSON preserves the admitted presentation hint");
    }
    next_user_context.reset();
    check(global.live_user_bytes() == 0, "No view copy keeps either User arena alive");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    readonly_persistence();
    view_lifetimes();
    std::cout << "Generated readonly views, governed persistence and explicit lifetimes passed\n";
}
