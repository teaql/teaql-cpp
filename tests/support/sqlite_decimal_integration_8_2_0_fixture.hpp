#pragma once
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/provider_sqlite/schema.hpp>
#include <teaql/sql/executor.hpp>
#include "../parity/fixture_value.hpp"
#include <sqlite3.h>

namespace decimal_integration {
inline std::string_view
option(const Json& input, std::string_view name, std::string_view fallback) {
    const auto* node = optional(input, name);
    return node ? text(*node) : fallback;
}

inline DataType data_type(std::string_view name) {
    constexpr std::string_view names[]{"Bool",
                                       "I64",
                                       "U64",
                                       "F64",
                                       "Decimal",
                                       "Text",
                                       "LargeText",
                                       "Json",
                                       "Date",
                                       "Timestamp",
                                       "Binary"};
    for (std::size_t index = 0; index < std::size(names); ++index) {
        if (name == names[index]) {
            return static_cast<DataType>(index);
        }
    }
    throw std::invalid_argument("Unknown fixture data type");
}

inline Value literal(Memory memory, const Json& input) {
    const auto kind = text(field(input, "kind"));
    if (kind == "typed_null") {
        return Value(memory, TypedNull{data_type(text(field(input, "value")))});
    }
    if (kind == "list") {
        Value::List values(memory);
        for (const auto& item : std::get<Json::Array>(field(input, "value").data)) {
            values.emplace_back(literal(memory, item));
        }
        return Value(memory, std::move(values));
    }
    return value(memory, input);
}

inline Expr expression(Memory memory, const Json& input) {
    const auto kind = text(field(input, "kind"));
    if (kind == "column") {
        return Expr::column(memory, text(field(input, "value")));
    }
    if (kind == "function") {
        constexpr std::string_view names[]{"Soundex",
                                           "Gbk",
                                           "Count",
                                           "Sum",
                                           "Avg",
                                           "Min",
                                           "Max",
                                           "Stddev",
                                           "StddevPop",
                                           "VarSamp",
                                           "VarPop",
                                           "BitAnd",
                                           "BitOr",
                                           "BitXor",
                                           "Identity",
                                           "CountDistinct"};
        Vector<Expr> args(memory);
        for (const auto& item : std::get<Json::Array>(field(input, "args").data)) {
            args.emplace_back(expression(memory, item));
        }
        for (std::size_t index = 0; index < std::size(names); ++index) {
            if (text(field(input, "function")) == names[index]) {
                return Expr::function(memory, static_cast<ExprFunction>(index), args);
            }
        }
        throw std::invalid_argument("Unknown fixture expression function");
    }
    if (kind == "binary") {
        constexpr std::string_view names[]{"Eq",
                                           "Ne",
                                           "Gt",
                                           "Gte",
                                           "Lt",
                                           "Lte",
                                           "Like",
                                           "NotLike",
                                           "In",
                                           "NotIn",
                                           "InLarge",
                                           "NotInLarge"};
        const auto& args = std::get<Json::Array>(field(input, "args").data);
        for (std::size_t index = 0; index < std::size(names); ++index) {
            if (text(field(input, "op")) == names[index]) {
                return Expr::binary(expression(memory, args[0]),
                                    static_cast<BinaryOp>(index),
                                    expression(memory, args[1]));
            }
        }
        throw std::invalid_argument("Unknown fixture binary operator");
    }
    if (kind == "between") {
        const auto& args = std::get<Json::Array>(field(input, "args").data);
        return Expr::between(memory,
                             text(field(args[0], "value")),
                             literal(memory, args[1]),
                             literal(memory, args[2]));
    }
    return Expr::value(memory, literal(memory, input));
}

inline AggregateFunction aggregate_function(std::string_view name) {
    constexpr std::string_view names[]{"Count",
                                       "Sum",
                                       "Avg",
                                       "Min",
                                       "Max",
                                       "Stddev",
                                       "StddevPop",
                                       "VarSamp",
                                       "VarPop",
                                       "BitAnd",
                                       "BitOr",
                                       "BitXor",
                                       "CountDistinct"};
    for (std::size_t index = 0; index < std::size(names); ++index) {
        if (name == names[index]) {
            return static_cast<AggregateFunction>(index);
        }
    }
    throw std::invalid_argument("Unknown fixture aggregate");
}

struct SchemaView final : teaql::SchemaProvider {
    const EntityDescriptor& entity;
    const EntityDescriptor* parent;

    explicit SchemaView(const EntityDescriptor& entity, const EntityDescriptor* parent = nullptr)
        : entity(entity), parent(parent) {}

    const EntityDescriptor* get_entity(std::string_view name) const override {
        return name == entity.name ? &entity : parent && name == parent->name ? parent : nullptr;
    }
};

using Executor = SqlDataServiceExecutor<MutationExecutorError, SqliteMutationExecutor>;

struct Fixture {
    GlobalContext& global;
    RuntimeLogger& logger;
    std::unique_ptr<UserContext> user_context;
    Memory memory;
    SqliteConnection& connection;
    SqliteMutationExecutor& provider;
    SqliteDialect& dialect;
    EntityDescriptor& entity;
    const EntityDescriptor* parent = nullptr;
    Executor* service = nullptr;

    Fixture(GlobalContext& global, const Json& input, std::string_view endpoint = "off")
        : global(global), logger(make_logger(global, endpoint)),
          user_context(global.make_user_context(logger)), memory(user_context->memory_resource()),
          connection(global.make_resource<SqliteConnection>()),
          provider(global.make<SqliteMutationExecutor>(connection)),
          dialect(user_context->make_resource<SqliteDialect>()),
          entity(user_context->make<EntityDescriptor>("Amount")) {
        entity.table("amounts");
        entity.property("id", DataType::I64).id().not_null();
        auto& amount = entity.property("amount", data_type(option(input, "type", "Decimal")));
        amount.column(option(input, "column", "amount"));
        auto setting = [&](std::string_view key,
                           unsigned fallback) -> std::optional<std::uint32_t> {
            const auto* node = optional(input, key);
            if (!node) {
                return amount.data_type == DataType::Decimal
                           ? std::optional<std::uint32_t>(fallback)
                           : std::nullopt;
            }
            if (std::holds_alternative<std::monostate>(node->data)) {
                return {};
            }
            return static_cast<std::uint32_t>(std::get<std::uint64_t>(node->data));
        };
        amount.numeric_precision = setting("precision", 19);
        amount.numeric_scale = setting("scale", 7);
        entity.property("other", DataType::I64);
        entity.property("real", DataType::F64);
        entity.property("flag", DataType::Bool);
        entity.property("text", DataType::Text);
        entity.property("bucket", DataType::Text);
        if (const auto* mask = optional(input, "mask"); mask && std::get<bool>(mask->data)) {
            entity.mask_fields({"amount"});
        }
        if (option(input, "form", "") == "layered") {
            auto& target = user_context->make<EntityDescriptor>("Bucket");
            target.table("bucket_roots");
            target.property("id", DataType::I64).id().not_null();
            target.property("name", DataType::Text);
            parent = &target;
            entity.relation("owner", "Bucket").local_key = "other";
        }
        auto& metadata = user_context->make<InMemoryMetadataStore>();
        metadata.register_entity(detail::clone_in(memory, entity));
        if (parent) {
            metadata.register_entity(detail::clone_in(memory, *parent));
        }
        user_context->set_metadata(*user_context, metadata);
        use_sqlite_provider(*user_context, global, provider);
        auto& schema = user_context->make_resource<SchemaView>(entity, parent);
        auto& state = user_context->make<SqlExecutorState>();
        service = &user_context->make<Executor>(dialect, provider, schema, state);
        if (!provider.table_exists(memory, "absent_integration_table")) {
            throw std::runtime_error("Cannot initialize the integration provider");
        }
    }

    static RuntimeLogger& make_logger(GlobalContext& global, std::string_view endpoint) {
        const auto memory = global.memory_resource();
        RuntimeLoggingOptions options(std::allocator_arg, Allocator(memory));
        options.environment.emplace(memory);
        options.environment->emplace(String("TEAQL_LOG_ENDPOINT", memory),
                                     String(endpoint, memory));
        return global.make_resource<RuntimeLogger>(options);
    }

    CompiledQuery raw(std::string_view sql) const {
        CompiledQuery result(std::allocator_arg, Allocator(memory));
        result.sql = sql;
        return result;
    }

    void execute(std::string_view sql) {
        auto result = provider.execute(memory, raw(sql));
        if (!result) {
            throw std::runtime_error(std::string(result.error().to_string(memory)));
        }
    }
};
}
