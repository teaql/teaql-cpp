#pragma once
#include <teaql/provider_sqlite/provider.hpp>
#include <teaql/provider_sqlite/dialect.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/sql/statistical.hpp>
#include <cmath>

namespace statistical_fixture {
using namespace teaql;

inline void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

inline SelectQuery query(Memory memory, std::string_view name) {
    return SelectQuery(std::allocator_arg, Allocator(memory), name);
}

struct Fixture {
    Memory memory;
    Vector<EntityDescriptor> descriptors;
    SqliteDialect dialect;
    SqliteConnection& connection;
    SqliteMutationExecutor& executor;

    explicit Fixture(UserContext& user_context)
        : memory(user_context.memory_resource()), descriptors(memory),
          connection(user_context.make_resource<SqliteConnection>()),
          executor(user_context.make<SqliteMutationExecutor>(connection)) {
        auto& school = descriptors.emplace_back("School");
        school.table("legacy_school");
        school.property("id", DataType::I64).id();
        school.property("capacity", DataType::I64, "Legacy Capacity");
        school.property("kind_id", DataType::I64, "Legacy Kind Key");
        school.relation("kind", "Kind").local("kind_id");
        auto& kind = descriptors.emplace_back("Kind");
        kind.table("legacy_kind");
        kind.property("id", DataType::I64).id();
        kind.property("label", DataType::Text, "Legacy Kind Label");
        kind.property("ordinal", DataType::I64);
        kind.property("platform_id", DataType::I64);
        kind.relation("platform", "Platform").local("platform_id");
        auto& platform = descriptors.emplace_back("Platform");
        platform.table("legacy_platform");
        platform.property("id", DataType::I64).id();
        platform.property("name", DataType::Text);
        execute(
            "CREATE TABLE legacy_school(id INTEGER PRIMARY KEY, \"Legacy Capacity\" INTEGER, \"Legacy Kind Key\" INTEGER)");
        execute(
            "CREATE TABLE legacy_kind(id INTEGER PRIMARY KEY, \"Legacy Kind Label\" TEXT, ordinal INTEGER, platform_id INTEGER)");
        execute("CREATE TABLE legacy_platform(id INTEGER PRIMARY KEY, name TEXT)");
        execute("INSERT INTO legacy_platform VALUES(1,'Campus')");
        execute("INSERT INTO legacy_kind VALUES(1001,'shared',1,1),(1002,'shared',2,1)");
        execute(
            "INSERT INTO legacy_school VALUES(1,800,1001),(2,800,1001),(3,800,1001),(4,800,1001),(5,100,1002)");
    }

    const EntityDescriptor* lookup(std::string_view name) const {
        for (const auto& descriptor : descriptors) {
            if (descriptor.name == name) {
                return &descriptor;
            }
        }
        return nullptr;
    }

    void execute(std::string_view sql) {
        CompiledQuery compiled(std::allocator_arg, Allocator(memory));
        compiled.sql = sql;
        check(executor.execute(memory, compiled).is_ok(), "fixture SQL execution succeeds");
    }

    StatisticalPlan plan(const SelectQuery& source) const {
        auto result = StatisticalPlan::build(memory, source, [&](auto name) {
            return lookup(name);
        });
        check(result.is_ok(), "fixture builds a valid logical plan");
        return std::move(result).value();
    }

    Vector<CompactRow> rows(const CompiledQuery& compiled) {
        auto result = executor.fetch_all_compact(memory, compiled);
        if (!result) {
            throw std::runtime_error("compiled statistical fixture SQL failed");
        }
        return std::move(result).value();
    }

    Vector<CompactRow> statistics(const SelectQuery& source) {
        auto logical = plan(source);
        auto compiled = compile_statistical_plan(memory, dialect, logical);
        auto result = decode_statistical_rows(memory, logical, rows(compiled));
        check(result.is_ok(), "driver labels decode into logical statistical paths");
        return std::move(result).value();
    }

    SelectQuery source(const SelectQuery& parent) const {
        auto source = query(memory, "School");
        source.group_by("kind_id")
            .count("schools")
            .avg("capacity", "mean")
            .sum("capacity", "total")
            .object_group_by("kind", "kind_id", parent);
        return source;
    }
};

inline const Value& field(const CompactRow& row, std::string_view name) {
    const auto* value = row.get(name);
    check(value != nullptr, "expected scalar result field is present");
    return *value;
}

inline const Value& nested(const CompactRow& row, std::string_view object, std::string_view name) {
    const auto* values = field(row, object).as_object();
    check(values != nullptr, "expected nested result object is present");
    auto found = values->find(name);
    check(found != values->end(), "expected nested result field is present");
    return found->second;
}

inline bool close(const Value& value, double expected) {
    auto number = value.try_f64();
    return number && std::abs(*number - expected) < 1e-10;
}
}
