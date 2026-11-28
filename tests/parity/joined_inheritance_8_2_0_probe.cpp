#include "../support/joined_inheritance_8_2_0_fixture.hpp"
#include <teaql/core/detail/model_json.hpp>
#include <teaql/core/detail/debug.hpp>
#include <filesystem>
#include <iostream>

using namespace joined_inheritance;

namespace {
Json describe(Memory memory, const EntityDescriptor& entity) {
    const auto& descriptor = entity.read();
    auto output = detail::model_json(memory);
    detail::model_put(output, "name", descriptor.name);
    detail::model_put(output, "table", descriptor.table_name);
    detail::model_put(output, "root", entity.inheritance_root().read().name);
    Json::Array fields(memory), relations(memory), children(memory);
    constexpr std::string_view types[]{"Bool",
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
    for (const auto& property : descriptor.properties) {
        auto field = detail::model_json(memory);
        detail::model_put(field, "name", property.name);
        detail::model_put(field, "column", property.column_name);
        detail::model_put(field, "type", types[static_cast<unsigned>(property.data_type)]);
        detail::model_put(field, "id", property.is_id);
        detail::model_put(field, "version", property.is_version);
        detail::model_put(field, "nullable", property.nullable);
        fields.emplace_back(std::move(field));
    }
    for (const auto& relation : descriptor.relations) {
        relations.emplace_back(relation.name);
    }
    for (const auto& child : descriptor.inheritance_children) {
        auto hint = detail::model_json(memory);
        detail::model_put(hint, "name", child.name);
        detail::model_put(hint, "table", child.table_name);
        detail::model_put(hint, "id", child.id_column);
        children.emplace_back(std::move(hint));
    }
    detail::model_put(output, "fields", std::move(fields));
    detail::model_put(output, "relations", std::move(relations));
    detail::model_put(output, "children", std::move(children));
    return output;
}

Json rows_json(Memory memory, std::span<const CompactRow> rows) {
    Json::Array result(memory);
    for (const auto& row : rows) {
        auto fields = detail::model_json(memory);
        for (const auto& [name, value] : row.iter()) {
            detail::model_put(fields, name, detail::debug_value(memory, value));
        }
        result.emplace_back(std::move(fields));
    }
    return Json(memory, std::move(result));
}

SelectQuery query(Memory memory,
                  const EntityDescriptor& entity,
                  const EntityDescriptor& root,
                  std::string_view form) {
    SelectQuery result(std::allocator_arg, Allocator(memory), entity.name);
    if (form == "select") {
        result.project("id").project("name");
    } else if (form == "group") {
        result.group_by("name").count("items");
    } else if (form == "decimal") {
        result.group_by("name").sum("fee", "total");
    } else if (form == "filter") {
        result.filter(Expr::eq(memory, "name", "value"));
    } else if (form == "search") {
        result.search_with_text("val");
    } else if (form == "partition") {
        result.partition_by("name").page(0, 1);
    } else if (form == "membership") {
        SelectQuery inner(std::allocator_arg, Allocator(memory), root.name);
        inner.project("id");
        result.filter(Expr::in_subquery(memory, "id", root, inner, "id"));
    }
    result.order_asc(form == "group" || form == "decimal" ? "name" : "id")
        .comment("Read joined inheritance")
        .purpose("Verify declaring storage and shared identity");
    return result;
}

Json observe_logical(Memory memory,
                     const Models& models,
                     const SqlDialect& dialect,
                     const Json& config) {
    const auto mode = option(config, "mode", "");
    auto output = detail::model_json(memory);
    try {
        const auto& leaf = models.values.back();
        if (mode == "metadata") {
            detail::model_put(output, "leaf", describe(memory, leaf));
            detail::model_put(output, "storage", describe(memory, leaf.storage_descriptor(memory)));
        } else if (mode == "policies") {
            auto policies = detail::model_json(memory);
            constexpr std::string_view names[]{"Unknown", "Plain", "Masked", "Credential"};
            for (const auto field :
                 {"id", "name", "fee", "password", "campus", "specialty", "missing"}) {
                detail::model_put(
                    policies,
                    field,
                    names[static_cast<unsigned>(SqlIntentRedactions::field_policy(leaf, field))]);
            }
            detail::model_put(output, "policies", std::move(policies));
        } else if (mode == "physical") {
            Vector<const EntityDescriptor*> logical(memory);
            logical.push_back(&leaf);
            std::optional<EntityDescriptor> conflicting;
            if (flag(config, "conflict")) {
                conflicting.emplace(std::allocator_arg, Allocator(memory), models.values.front());
                conflicting->table("conflicting_root");
                logical.push_back(&*conflicting);
            }
            Json::Array entities(memory);
            for (const auto& entity : physical_entity_descriptors(memory, logical)) {
                entities.emplace_back(describe(memory, entity));
            }
            detail::model_put(output, "entities", std::move(entities));
        } else if (mode == "columns") {
            const auto value = mapped_column(config, text(field(config, "column")));
            const std::array<std::string_view, 1> columns{value};
            validate_inherited_storage_columns(memory, leaf, columns);
            detail::model_put(output, "entities", Json::Array(memory));
        } else if (mode == "compile") {
            auto selected =
                query(memory, leaf, models.values.front(), option(config, "form", "all"));
            const auto compiled = dialect.compile_select(memory, leaf, selected);
            detail::model_put(output, "sql", compiled.sql);
            Json::Array params(memory), policies(memory);
            constexpr std::string_view names[]{"Unknown", "Plain", "Masked", "Credential"};
            for (const auto& parameter : compiled.params) {
                params.emplace_back(detail::debug_value(memory, parameter));
            }
            for (const auto policy : compiled.log_context.parameter_policies) {
                policies.emplace_back(names[static_cast<unsigned>(policy)]);
            }
            detail::model_put(output, "params", std::move(params));
            detail::model_put(output, "policies", std::move(policies));
        } else {
            throw std::invalid_argument("Unknown logical joined observation mode");
        }
    } catch (const SqlCompileError& error) {
        detail::model_put(output, "error", error.to_string(memory));
    }
    return output;
}

Json observe(Fixture& fixture, const Json& config) {
    const auto memory = fixture.memory;
    const auto mode = option(config, "mode", "");
    auto output = detail::model_json(memory);
    try {
        const auto& leaf = fixture.leaf();
        if (mode == "read") {
            const auto form = option(config, "form", "all");
            const auto index = form == "parent"   ? 0
                               : form == "middle" ? fixture.models.values.size() / 2
                                                  : fixture.models.values.size() - 1;
            const auto& entity = fixture.models.values[index];
            auto selected = query(memory, entity, fixture.models.values.front(), form);
            const auto compiled = fixture.dialect.compile_select(memory, entity, selected);
            detail::model_put(output, "sql", compiled.sql);
            Json::Array params(memory), policies(memory);
            constexpr std::string_view names[]{"Unknown", "Plain", "Masked", "Credential"};
            for (const auto& parameter : compiled.params) {
                params.emplace_back(detail::debug_value(memory, parameter));
            }
            for (const auto policy : compiled.log_context.parameter_policies) {
                policies.emplace_back(names[static_cast<unsigned>(policy)]);
            }
            detail::model_put(output, "params", std::move(params));
            detail::model_put(output, "policies", std::move(policies));
            if (mode == "read") {
                const auto& schema = fixture.user_context->ensure_schema().wait();
                if (!schema) {
                    detail::model_put(output, "error", schema.error().to_string(memory));
                } else {
                    fixture.seed();
                    QueryRequest request(
                        std::allocator_arg, Allocator(memory), selected, false, false);
                    if (form == "stream" || form == "early") {
                        auto& stream = fixture.service.query_stream(memory, std::move(request), 1);
                        Vector<CompactRow> rows(memory);
                        Json::Array chunks(memory);
                        while (const auto* next = stream.wait_next()) {
                            if (!*next) {
                                detail::model_put(output, "error", next->error().to_string(memory));
                                break;
                            }
                            chunks.emplace_back(next->value().rows.size());
                            for (const auto& row : next->value().rows) {
                                rows.emplace_back(row);
                            }
                            if (form == "early") {
                                stream.cancel();
                                break;
                            }
                        }
                        detail::model_put(output, "rows", rows_json(memory, rows));
                        detail::model_put(output, "chunks", std::move(chunks));
                    } else {
                        const auto& result =
                            fixture.service.query(memory, std::move(request)).wait();
                        if (result) {
                            detail::model_put(
                                output, "rows", rows_json(memory, result.value().rows));
                        } else {
                            detail::model_put(output, "error", result.error().to_string(memory));
                        }
                    }
                }
            }
        } else if (mode == "ensure") {
            if (flag(config, "legacy")) {
                String sql("CREATE TABLE ", memory);
                sql.append(fixture.dialect.quote_ident(memory, leaf.table_name)).append(" (");
                for (std::size_t index = 0; index < leaf.properties.size(); ++index) {
                    if (index) {
                        sql.append(", ");
                    }
                    sql.append(
                        fixture.dialect.column_definition_sql(memory, leaf.properties[index]));
                }
                sql.push_back(')');
                fixture.execute(sql);
            }
            for (unsigned attempt = 0; attempt < 2; ++attempt) {
                const auto& result = fixture.user_context->ensure_schema().wait();
                if (!result) {
                    detail::model_put(output, "error", result.error().to_string(memory));
                }
            }
            const auto snapshot = fixture.provider.fetch_all_compact(
                memory,
                fixture.raw(
                    "SELECT name, sql FROM sqlite_master WHERE type='table' ORDER BY name"));
            if (!snapshot) {
                throw std::runtime_error("Cannot snapshot joined schema");
            }
            detail::model_put(output, "schema", rows_json(memory, snapshot.value()));
            detail::model_put(output,
                              "autocommit",
                              sqlite3_get_autocommit(fixture.connection.native_handle()) != 0);
        } else if (mode == "ids") {
            auto& generator = fixture.global.make_resource<FamilyIds>();
            fixture.user_context->set_internal_id_generator(fixture.global, generator);
            Json::Array ids(memory), spaces(memory);
            for (const auto name : {std::string_view(leaf.name),
                                    std::string_view("School"),
                                    std::string_view(leaf.name),
                                    std::string_view("Unrelated")}) {
                auto result = fixture.user_context->next_id(name);
                if (!result) {
                    throw std::runtime_error("Fixture ID allocation failed");
                }
                ids.emplace_back(result.value());
            }
            auto& entity = fixture.user_context->make<IdentityProbe>();
            auto initialized = fixture.user_context->initialize_generated_bootstrap_entity(
                entity, leaf.name, 1001);
            if (!initialized) {
                throw std::runtime_error("Fixture floor allocation failed");
            }
            ids.emplace_back(fixture.user_context->next_id(leaf.name).value());
            for (const auto& [name, count] : generator.counts) {
                (void)count;
                spaces.emplace_back(name);
            }
            detail::model_put(output, "ids", std::move(ids));
            detail::model_put(output, "spaces", std::move(spaces));
            detail::model_put(output, "new", entity.is_new());
        } else {
            throw std::invalid_argument("Unknown joined observation mode");
        }
    } catch (const SqlCompileError& error) {
        detail::model_put(output, "error", error.to_string(memory));
    }
    return output;
}
}

int main() {
    constexpr std::string_view bootstrap = "inheritance_bootstrap.log";
    if (std::filesystem::exists(bootstrap)) {
        throw std::invalid_argument("The joined observer requires an owned empty directory");
    }
    for (std::string line; std::getline(std::cin, line);) {
        GlobalContext global;
        const auto test_case = Json::parse(global.memory_resource(), line);
        if (!test_case) {
            throw std::invalid_argument("Invalid joined observer input");
        }
        const auto& input = field(*test_case, "input");
        const auto mode = option(input, "mode", "");
        if (mode == "metadata" || mode == "policies" || mode == "physical" || mode == "columns" ||
            mode == "compile") {
            const auto memory = global.memory_resource();
            auto& models = global.make<Models>(input);
            auto& dialect = global.make_resource<SqliteDialect>();
            auto result = detail::model_json(memory);
            detail::model_put(result, "name", text(field(*test_case, "name")));
            detail::model_put(result, "output", observe_logical(memory, models, dialect, input));
            std::cout << result.dump(memory) << '\n';
        } else {
            Fixture fixture(global, input);
            auto result = detail::model_json(fixture.memory);
            detail::model_put(result, "name", text(field(*test_case, "name")));
            detail::model_put(result, "output", observe(fixture, input));
            std::cout << result.dump(fixture.memory) << '\n';
        }
    }
    if (std::filesystem::exists(bootstrap) && !std::filesystem::remove(bootstrap)) {
        throw std::runtime_error("Cannot remove the owned joined bootstrap log");
    }
}
