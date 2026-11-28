#include <cpp_native_metadata.hpp>
#include <iostream>
#include <sqlite3.h>

namespace {
using namespace teaql;
using namespace cpp_native_metadata;

template <class Model>
using Query = EntityQuery<Model, cpp_native_metadata::DataServiceExecutor>;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void value_semantics(UserContext& user_context) {
    auto source = Query<Enrollment>(user_context).aggregateCount("rows");
    auto parent = source.rollUpTo(
        "school", "school_id", Query<School>(user_context).unlimited(), "rollUpToSchool");
    auto first = source.selection();
    auto detached = source;
    auto independent_parent = parent;
    independent_parent.limit(1);
    check(source.selection() == first, "An ordinary parent copy detaches publication identity");
    parent.limit(2);
    check(source.selection() != first && detached.selection() == first,
          "Parent modifications stay live while a source copy freezes its targets");
    check(source.queryOptions().object_group_bys.empty() &&
              source.selection().query_options.object_group_bys.size() == 1,
          "Raw options and resolved selections retain the source boundary");
    auto before_failure = source.selection();
    bool failed = false;
    try {
        parent.mutate_selection([&](SelectQuery& query) {
            query.comment("Incomplete adapter");
            throw std::runtime_error("original callback error");
        });
    } catch (const std::runtime_error& error) {
        failed = std::string_view(error.what()) == "original callback error";
    }
    check(failed && source.selection() == before_failure,
          "A failed adapter preserves the original error and last successful publication");
    parent.comment("Complete adapter");
    check(source.selection() != before_failure, "The next successful adapter publishes normally");
    auto marker = std::move(parent).returnType<int>();
    marker.rawSqlFilter("id > 0");
    auto after_marker = source.selection();
    check(after_marker != before_failure,
          "Rvalue return-marker adaptation transfers live identity");
    auto purposed =
        std::move(marker).purpose("Retain the parent publication across intent staging");
    purposed.limit(3);
    check(source.selection() != after_marker, "Rvalue purpose staging transfers live identity");
    bool moved = false;
    try {
        (void)marker.query();
    } catch (const std::logic_error&) {
        moved = true;
    }
    check(moved, "Transferred wrappers reject later access");
    auto converted = std::move(detached).intoQuery();
    check(converted.object_group_bys.size() == 1 && converted.predicate,
          "Consuming conversion freezes and materializes the complete resolved selection");
}

void execution_snapshot(UserContext& user_context) {
    auto executor = setup(user_context);
    auto* database = user_context.get(executor).transport.connection().native_handle();
    check(
        sqlite3_exec(
            database,
            "INSERT INTO school_data(id,platform,name,rank,optional_rank,payload,advisor,version) "
            "VALUES(11,1,'excluded',1,NULL,NULL,NULL,1),"
            "(21,1,'included',2,NULL,NULL,NULL,1);"
            "INSERT INTO enrollment_data(id,school,note,version) "
            "VALUES(101,21,'first',1),(102,11,'second',1),(103,21,'third',1);",
            nullptr,
            nullptr,
            nullptr) == SQLITE_OK,
        "Seed distinct parent populations for an actual SQLite execution");
    auto memory = user_context.memory_resource();
    auto source = Query<Enrollment>(user_context).aggregateCount("rows");
    auto parent = source.rollUpTo("school",
                                  "school_id",
                                  Query<School>(user_context)
                                      .unlimited()
                                      .andFilter(Expr::eq(memory, "rank", std::int32_t(2))),
                                  "rollUpToSchool");
    auto executable = std::move(source)
                          .comment("Read the selected school population")
                          .purpose("Freeze live targets before returning asynchronous work");
    const auto& initial = require_value(executable.executeForRows(user_context).wait());
    check(initial.data.size() == 1 && initial.data[0].get("rows") &&
              initial.data[0].get("rows")->try_u64() == 2,
          "The initial live target selects its actual SQLite population");
    auto& frozen = executable.executeForRows(user_context);
    parent.andFilter(Expr::eq(memory, "rank", std::int32_t(9)));
    const auto& rows = frozen.wait();
    check(bool(rows), "The frozen query executes through the SQLite provider");
    check(rows.value().data.empty(),
          "A live target changed before first poll is resolved when execution starts");
    const auto& next = executable.executeForRows(user_context).wait();
    check(next && next.value().data.empty(), "The next execution sees the new parent publication");
}

void graph_errors(UserContext& user_context) {
    Vector<Query<School>> chain(user_context.memory_resource());
    for (std::size_t index = 0; index <= 65; ++index) {
        chain.emplace_back(user_context);
    }
    for (std::size_t index = 0; index < 65; ++index) {
        chain[index + 1] = chain[index].rollUpTo(
            "parent", "parent_id", std::move(chain[index + 1]), "rollUpToParent");
    }
    auto executable = std::move(chain.front())
                          .comment("Reject an excessively deep graph")
                          .purpose("Validate graph before provider lookup or observation");
    auto reject = [](const auto& result) {
        check(
            !result &&
                result.error().kind() ==
                    DataServiceError<
                        typename cpp_native_metadata::DataServiceExecutor::Error>::Kind::Runtime &&
                result.error().runtime_error().kind() == RuntimeError::Kind::Graph &&
                result.error().runtime_error().message() ==
                    "cyclic or excessively deep roll-up configuration",
            "Every execution facade preserves the source Graph result before provider lookup");
    };
    reject(executable.executeForList(user_context).wait());
    reject(executable.executeForOne(user_context).wait());
    reject(executable.executeForCount(user_context).wait());
    reject(executable.executeForExists(user_context).wait());
    reject(executable.executeForPage(user_context, 0, 2).wait());
    reject(executable.executeForRows(user_context).wait());
    reject(executable.executeForStream(user_context).wait());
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
        module(*user_context).apply_to(*user_context);
        auto source = Query<Enrollment>(*user_context);
        auto parent =
            source.rollUpTo("school", "school_id", Query<School>(*user_context), "rollUpToSchool");
        auto previous = source.selection();
        String text(32768, 'x', user_context->memory_resource());
        bool failed = false;
        try {
            auto publication = parent.publication_scope();
            parent.comment(text);
            upstream.fail = true;
        } catch (const std::bad_alloc&) {
            failed = true;
        }
        upstream.fail = false;
        check(failed && source.selection() == previous,
              "Publication allocation failure preserves the entire preceding target snapshot");
        parent.comment("Successfully recovered");
        check(source.selection() != previous,
              "A later complete mutation can publish after failure");
        source.comment(text);
        bool failed_binding = false;
        for (std::size_t attempt = 0; attempt < 128 && !failed_binding; ++attempt) {
            auto before_binding = source.selection();
            auto replacement = Query<School>(*user_context).comment(text).limit(attempt + 9);
            upstream.fail = true;
            try {
                auto returned = source.rollUpTo(
                    "school", "school_id", std::move(replacement), "rollUpToSchoolWith");
            } catch (const std::bad_alloc&) {
                failed_binding = true;
            }
            upstream.fail = false;
            if (failed_binding) {
                check(source.selection() == before_binding,
                      "A failed binding preserves source payload and publication links");
            }
        }
        check(failed_binding, "The binding fixture must actually reach a refused block allocation");
    }
    user_context.reset();
    check(global.live_user_bytes() == 0, "Failed publication retains no User arena blocks");
}

void lifetimes() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto next_user_context = global.make_user_context();
    module(*user_context).apply_to(*user_context);
    module(*next_user_context).apply_to(*next_user_context);
    auto escaped = [&] {
        value_semantics(*user_context);
        graph_errors(*user_context);
        execution_snapshot(*user_context);
        auto source = Query<Enrollment>(*user_context).copyToGlobal(*user_context);
        auto parent = source.rollUpTo("school",
                                      "school_id",
                                      Query<School>(*user_context).copyToGlobal(*user_context),
                                      "rollUpToSchool");
        auto frozen = source.copyTo(*next_user_context);
        auto first = frozen.selection();
        parent.comment("A later Global parent update");
        check(frozen.selection() == first && source.selection() != first,
              "Explicit destination copies freeze and detach nested Global targets");
        bool foreign = false;
        try {
            source.rollUpTo(
                "school", "school_id", Query<School>(*next_user_context), "rollUpToSchool");
        } catch (const ReferenceError&) {
            foreign = true;
        }
        check(foreign, "Foreign Context binding is rejected before publication changes");
        return std::tuple(std::move(source), std::move(parent), std::move(frozen));
    }();
    bool original_error = false;
    try {
        std::get<1>(escaped).mutate_selection([&](SelectQuery&) {
            user_context.reset();
            throw std::runtime_error("Close the original binding during a failed adapter");
        });
    } catch (const std::runtime_error& error) {
        original_error =
            std::string_view(error.what()) == "Close the original binding during a failed adapter";
    }
    check(original_error && !user_context, "Closing during unwind preserves the original failure");
    bool expired = false;
    try {
        (void)std::get<0>(escaped).selection();
    } catch (const ReferenceError&) {
        expired = true;
    }
    check(expired, "Live query values never extend their User Context lifetime");
    {
        auto source = std::get<0>(escaped).rebindGlobal(*next_user_context);
        auto parent = std::get<1>(escaped).rebindGlobal(*next_user_context);
        auto first = source.selection();
        parent.limit(7);
        check(source.selection() != first && std::get<2>(escaped).selection() != source.selection(),
              "Explicit Global rebinding preserves live identity without reviving frozen copies");
    }
    next_user_context.reset();
    check(global.live_user_bytes() == 0, "All User blocks are reclaimed after query shutdown");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    lifetimes();
    failed_publication();
    std::cout << "Query publication facade 8.2.0 passed\n";
}
