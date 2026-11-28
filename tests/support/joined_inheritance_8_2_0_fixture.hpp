#pragma once
#include "sqlite_decimal_integration_8_2_0_fixture.hpp"
#include <teaql/sql/inheritance.hpp>
#include <teaql/runtime/event.hpp>
#include <charconv>
#include <algorithm>

namespace joined_inheritance {
using namespace teaql;
using ::field;
using ::optional;
using decimal_integration::option;
using ::text;

struct Models {
    using allocator_type = Allocator;
    Vector<EntityDescriptor> values;

    Models(std::allocator_arg_t, Allocator, const Json&);
};

inline std::size_t number(const Json& value, std::string_view key, std::size_t fallback) {
    const auto* item = optional(value, key);
    if (!item) {
        return fallback;
    }
    if (const auto* value = std::get_if<std::uint64_t>(&item->data)) {
        return static_cast<std::size_t>(*value);
    }
    if (const auto* value = std::get_if<std::int64_t>(&item->data); value && *value >= 0) {
        return static_cast<std::size_t>(*value);
    }
    throw std::invalid_argument("Invalid fixture integer");
}

inline bool flag(const Json& value, std::string_view key, bool fallback = false) {
    const auto* item = optional(value, key);
    return item ? std::get<bool>(item->data) : fallback;
}

inline String node_name(Memory memory, std::size_t index) {
    constexpr std::string_view common[]{"School", "Academy", "TrainingAcademy"};
    if (index < std::size(common)) {
        return String(common[index], memory);
    }
    char digits[24];
    const auto end = std::to_chars(digits, digits + sizeof(digits), index).ptr;
    String result("Layer", memory);
    result.append(digits, end);
    return result;
}

inline String own_field(Memory memory, std::size_t index) {
    if (index == 1) {
        return String("campus", memory);
    }
    if (index == 2) {
        return String("specialty", memory);
    }
    auto name = node_name(memory, index);
    name.insert(0, "field_");
    return name;
}

inline std::string_view mapped_column(const Json& config, std::string_view name) {
    const auto columns = option(config, "columns", "default");
    if (columns == "legacy") {
        if (name == "id") {
            return "Legacy ID";
        }
        if (name == "version") {
            return "Revision";
        }
        if (name == "name") {
            return "Legacy Name";
        }
    }
    if (columns == "unicode") {
        if (name == "id") {
            return "编号";
        }
        if (name == "version") {
            return "版本";
        }
        if (name == "name") {
            return "校名";
        }
    }
    return name;
}

inline Vector<EntityDescriptor> descriptors(Memory memory, const Json& config) {
    const auto depth = number(config, "depth", 2);
    Vector<EntityDescriptor> result(memory);
    result.reserve(depth + 1);
    const auto invalid = option(config, "invalid", "");
    const auto style = option(config, "style", "declared");
    for (std::size_t index = 0; index <= depth; ++index) {
        auto name = node_name(memory, index);
        EntityDescriptor node(std::allocator_arg, Allocator(memory), name);
        if (index == 0) {
            if (invalid != "missing_id") {
                node.property("id", DataType::I64, mapped_column(config, "id")).id().not_null();
            }
            if (invalid != "missing_version") {
                node.property("version", DataType::I64, mapped_column(config, "version"))
                    .version()
                    .not_null();
            }
            node.property("name", DataType::Text, mapped_column(config, "name"));
            node.property("password", DataType::Text);
            node.property("fee", DataType::Decimal)
                .with_numeric_precision(19)
                .with_numeric_scale(7);
            node.relation("root_link", "External").local("id").detached();
        } else {
            const auto field = own_field(memory, index);
            if (style == "full") {
                for (const auto& property : result.back().properties) {
                    node.property(property);
                }
                for (const auto& relation : result.back().relations) {
                    node.relation(relation);
                }
            }
            if (style == "before") {
                node.property(field, DataType::Text);
            }
            node.inherits(result.back());
            if (style != "before") {
                node.property(field, DataType::Text);
            }
            node.relation("own_link", "External").local(field).detached();
            if (index == depth && invalid == "repeated_name") {
                node.name = result.front().name;
            }
            if (index == depth && invalid == "repeated_table") {
                node.table_name = result.front().table_name;
            }
            if (index == depth && invalid == "duplicate_column") {
                node.properties.back().column_name = mapped_column(config, "id");
            }
        }
        if (flag(config, "hints", true) && index < depth) {
            auto child_name = node_name(memory, index + 1);
            auto child_table = default_table_name(memory, child_name);
            node.inheritance_child(child_name, child_table, mapped_column(config, "id"));
        }
        if (option(config, "route", "default") == "named") {
            node.service("edge");
        }
        if (index == depth && invalid == "cross_route") {
            node.service("other");
        }
        const auto policy = option(config, index == 0 ? "root_policy" : "child_policy", "plain");
        if (policy != "unknown") {
            node.mask_fields({});
        }
        if (policy == "mask") {
            node.mask_fields({index == 0 ? "name" : "campus"});
        }
        result.emplace_back(std::move(node));
    }
    if (invalid == "incompatible_column" || invalid == "incompatible_type") {
        for (auto& property : result.back().properties) {
            if (property.name == "name") {
                if (invalid == "incompatible_column") {
                    property.column_name = "wrong";
                } else {
                    property.data_type = DataType::I64;
                }
            }
        }
    }
    return result;
}

inline Models::Models(std::allocator_arg_t, Allocator a, const Json& config)
    : values(descriptors(a.resource(), config)) {}

struct Schema final : SchemaProvider {
    const Models& models;

    explicit Schema(const Models& models) : models(models) {}

    const EntityDescriptor* get_entity(std::string_view name) const override {
        for (const auto& entity : models.values) {
            if (entity.name == name) {
                return &entity;
            }
        }
        return nullptr;
    }
};

// The original derive-only carrier has no runtime-state member: Entity's
// default mark_as_new hook is a no-op. Stateful generated models are tested
// separately, so this observer must retain the original carrier's defaults.
struct IdentityProbe : EntityDefaults<IdentityProbe> {
    using allocator_type = Allocator;
    static constexpr std::string_view ENTITY_NAME = "IdentityProbe";
    Memory resource;
    std::uint64_t id = 1001;
    std::int64_t version = 0;

    IdentityProbe(std::allocator_arg_t, Allocator a) : resource(a.resource()) {}

    IdentityProbe(std::allocator_arg_t, Allocator a, const IdentityProbe& other)
        : resource(a.resource()), id(other.id), version(other.version) {}

    IdentityProbe(const IdentityProbe&) = delete;
    IdentityProbe(IdentityProbe&&) noexcept = default;

    Memory memory_resource() const {
        return resource;
    }

    static EntityDescriptor entity_descriptor(Memory memory) {
        EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), ENTITY_NAME);
        descriptor.property("id", DataType::U64).id();
        descriptor.property("version", DataType::I64).version();
        return descriptor;
    }

    static Result<IdentityProbe, EntityError> from_compact_row(Memory memory, CompactRow row) {
        IdentityProbe result(std::allocator_arg, Allocator(memory));
        if (const auto* value = row.get("id")) {
            result.id = value->try_u64().value();
        }
        if (const auto* value = row.get("version")) {
            result.version = value->try_i64().value();
        }
        return Result<IdentityProbe, EntityError>::ok(memory, std::move(result));
    }

    MutationValues into_values() && {
        MutationValues values(resource);
        values.fields.emplace("id", Value(resource, id));
        values.fields.emplace("version", Value(resource, version));
        return values;
    }
};

static_assert(Entity<IdentityProbe>);

class FamilyIds final : public InternalIdGenerator {
public:
    using allocator_type = Allocator;
    mutable std::pmr::map<String, std::uint64_t, std::less<>> counts;

    FamilyIds(std::allocator_arg_t, Allocator a) : counts(std::less<>{}, a.resource()) {}

    Result<std::uint64_t, RuntimeError> generate_id(Memory memory,
                                                    std::string_view name) const override {
        auto& counter =
            counts.try_emplace(String(name, counts.get_allocator().resource()), 0).first->second;
        if (counter == UINT64_MAX) {
            return Result<std::uint64_t, RuntimeError>::err(
                memory, RuntimeError::id_generation(memory, "fixture counter exhausted"));
        }
        return Result<std::uint64_t, RuntimeError>::ok(memory, ++counter);
    }

protected:
    Result<std::monostate, RuntimeError>
    do_ensure_floor(Memory memory, std::string_view name, std::uint64_t floor) const override {
        auto& counter =
            counts.try_emplace(String(name, counts.get_allocator().resource()), 0).first->second;
        counter = std::max(counter, floor);
        return Result<std::monostate, RuntimeError>::ok(memory, {});
    }
};

using Executor = SqlDataServiceExecutor<MutationExecutorError, SqliteMutationExecutor>;

struct Fixture {
    GlobalContext& global;
    RuntimeLogger& logger;
    std::unique_ptr<UserContext> user_context;
    Memory memory;
    Models& models;
    SqliteConnection& connection;
    SqliteMutationExecutor& provider;
    SqliteDialect& dialect;
    Executor& service;

    Fixture(GlobalContext& global,
            const Json& config,
            std::string_view endpoint = "inheritance_bootstrap.log")
        : global(global), logger(decimal_integration::Fixture::make_logger(global, endpoint)),
          user_context(global.make_user_context(logger)), memory(user_context->memory_resource()),
          models(user_context->make<Models>(config)),
          connection(global.make_resource<SqliteConnection>()),
          provider(global.make<SqliteMutationExecutor>(connection)),
          dialect(user_context->make_resource<SqliteDialect>()),
          service(user_context->make<Executor>(dialect,
                                               provider,
                                               user_context->make_resource<Schema>(models),
                                               user_context->make<SqlExecutorState>())) {
        auto& metadata = user_context->make_resource<InMemoryMetadataStore>();
        for (std::size_t index = 0; index < models.values.size(); ++index) {
            if (!flag(config, "leaf_only") || index + 1 == models.values.size()) {
                metadata.register_entity(detail::clone_in(memory, models.values[index]));
            }
        }
        user_context->with_metadata(*user_context, metadata);
        use_sqlite_provider(*user_context, global, provider);
    }

    const EntityDescriptor& leaf() const {
        return models.values.back();
    }

    CompiledQuery raw(std::string_view sql) const {
        CompiledQuery result(std::allocator_arg, Allocator(memory));
        result.sql = sql;
        return result;
    }

    void execute(std::string_view sql) const {
        auto result = provider.execute(memory, raw(sql));
        if (!result) {
            throw std::runtime_error("Invalid joined-inheritance fixture SQL");
        }
    }

    void seed() const {
        for (std::size_t index = 0; index < models.values.size(); ++index) {
            const auto physical = models.values[index].storage_descriptor(memory);
            String sql("INSERT INTO ", memory);
            sql.append(dialect.quote_ident(memory, physical.table_name)).append(" (");
            String fields(memory);
            for (const auto& property : physical.properties) {
                if (!fields.empty()) {
                    fields.append(", ");
                }
                fields.append(dialect.quote_ident(memory, property.column_name));
            }
            sql.append(fields).append(") VALUES ");
            for (std::size_t id = index + 1; id <= models.values.size(); ++id) {
                if (id != index + 1) {
                    sql.append(", ");
                }
                sql.push_back('(');
                for (std::size_t field_index = 0; field_index < physical.properties.size();
                     ++field_index) {
                    const auto& property = physical.properties[field_index];
                    if (field_index) {
                        sql.append(", ");
                    }
                    if (property.is_id) {
                        char digits[24];
                        const auto end = std::to_chars(digits, digits + sizeof(digits), id).ptr;
                        sql.append(digits, end);
                    } else if (property.is_version) {
                        sql.push_back('1');
                    } else if (property.name == "fee") {
                        sql.append(id % 2 ? "'3.50'" : "'-1.25'");
                    } else if (property.name == "password") {
                        sql.append("NULL");
                    } else {
                        sql.append("'value'");
                    }
                }
                sql.push_back(')');
            }
            execute(sql);
        }
    }
};
}
