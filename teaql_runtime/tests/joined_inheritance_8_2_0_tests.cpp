#include "../../tests/support/joined_inheritance_8_2_0_fixture.hpp"
#include "../../examples/generated/include/cpp_examples.hpp"
#include <iostream>

using namespace joined_inheritance;

namespace {
void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

void copies() {
    GlobalContext global;
    auto source_user_context = global.make_user_context();
    auto destination_user_context = global.make_user_context();
    auto& parent = source_user_context->make<EntityDescriptor>("School");
    parent.property("id", DataType::I64).id().not_null();
    parent.property("version", DataType::I64).version().not_null();
    parent.property("name", DataType::Text, "A sufficiently long physical column name");
    parent.inheritance_child("Academy", "A sufficiently long child table name", "id");
    auto& child = destination_user_context->make<EntityDescriptor>("Academy");
    child.inherits(parent);
    child.property("campus", DataType::Text);
    parent.mask_fields({"name"});
    check(!child.joined_parent->audit_mask_fields_declared,
          "Changing an original descriptor cannot mutate a retained parent snapshot");
    check(child.joined_parent->memory_resource() == destination_user_context->memory_resource() &&
              child.joined_parent->properties[2].column_name.get_allocator().resource() ==
                  destination_user_context->memory_resource() &&
              child.joined_parent->inheritance_children[0].table_name.get_allocator().resource() ==
                  destination_user_context->memory_resource(),
          "Every nested metadata allocation belongs to the explicit destination Context");
    source_user_context->close();
    check(child.inheritance_root().name == "School" && child.properties.size() == 4,
          "A complete parent snapshot survives source Context close without borrowing it");
    auto physical = child.storage_descriptor(global.memory_resource());
    EntityDescriptor retained(
        std::allocator_arg, Allocator(global.memory_resource()), std::move(child));
    check(
        physical.properties.size() == 2 && !physical.version_property() && !physical.joined_parent,
        "A physical child retains its identity and declared fields, without a copied root version");
    destination_user_context->close();
    check(physical.properties[1].name == "campus" && retained.inheritance_root().name == "School" &&
              retained.joined_parent->properties[2].column_name.get_allocator().resource() ==
                  global.memory_resource() &&
              global.live_user_bytes() == 0,
          "Destination-owned storage metadata survives both source Contexts");
}

void schema() {
    const auto baseline = sqlite3_memory_used();
    {
        GlobalContext global;
        const auto config = Json::parse(global.memory_resource(),
                                        "{\"depth\":2,\"leaf_only\":true,\"columns\":\"legacy\"}");
        Fixture fixture(global, *config, "off");
        const auto& ensured = fixture.user_context->ensure_schema().wait();
        check(ensured.is_ok(), "Only-leaf registration must create the whole physical ancestry");
        for (std::size_t index = 0; index < fixture.models.values.size(); ++index) {
            const auto& entity = fixture.models.values[index];
            String sql("PRAGMA table_info(", fixture.memory);
            sql.append(fixture.dialect.quote_ident(fixture.memory, entity.table_name)).append(")");
            auto columns = fixture.provider.fetch_all_compact(fixture.memory, fixture.raw(sql));
            check(
                columns && columns.value().size() == (index == 0 ? 5 : 2),
                "Inherited columns belong to declaring tables rather than repeated child storage");
            if (index) {
                String fk("PRAGMA foreign_key_list(", fixture.memory);
                fk.append(fixture.dialect.quote_ident(fixture.memory, entity.table_name))
                    .append(")");
                auto keys = fixture.provider.fetch_all_compact(fixture.memory, fixture.raw(fk));
                check(keys && keys.value().size() == 1,
                      "A synthetic schema-only key joins each child to its direct parent");
            }
        }
        fixture.seed();
        auto& query = fixture.user_context->make<SelectQuery>(fixture.leaf().name);
        query.comment("Read joined leaf")
            .purpose("Verify declaring-table hydration")
            .order_asc("id");
        auto& stream = fixture.service.query_stream(
            fixture.memory,
            QueryRequest(std::allocator_arg, Allocator(fixture.memory), query, false, false),
            1);
        const auto* first = stream.wait_next();
        check(first && *first && first->value().rows.size() == 1 &&
                  first->value().rows[0].get("name")->try_text() == "value" &&
                  first->value().rows[0].get("specialty")->try_text() == "value",
              "The typed leaf stream reads root and leaf values through one joined population");
        fixture.user_context->close();
        check(global.live_user_bytes() == 0,
              "Closing Context cancels the joined cursor before reclaiming its metadata");
    }
    check(sqlite3_memory_used() == baseline,
          "Joined schema and cursor execution release all native resources");
}

void ids_and_privacy() {
    GlobalContext global;
    const auto config =
        Json::parse(global.memory_resource(),
                    "{\"depth\":2,\"root_policy\":\"mask\",\"child_policy\":\"plain\"}");
    Fixture fixture(global, *config, "off");
    auto& ids = global.make_resource<FamilyIds>();
    fixture.user_context->set_internal_id_generator(global, ids);
    check(fixture.user_context->next_id("Academy").value() == 1 &&
              fixture.user_context->next_id("School").value() == 2 &&
              fixture.user_context->next_id("TrainingAcademy").value() == 3 &&
              fixture.user_context->next_id("Unrelated").value() == 1,
          "All descendants share the root ID space while unrelated types remain independent");
    auto& entity = fixture.user_context->make<cpp_examples::Product>();
    auto floor = fixture.user_context->initialize_generated_bootstrap_entity(
        entity, "TrainingAcademy", 1001);
    check(floor && entity.is_new() && fixture.user_context->next_id("Academy").value() == 1002,
          "Fixed generated IDs advance the family root floor before marking the entity new");
    check(ids.counts.size() == 2 && ids.counts.contains("School") &&
              ids.counts.contains("Unrelated"),
          "The allocator receives canonical family roots without subtype counter aliases");
    auto& default_entity = fixture.user_context->make<IdentityProbe>();
    auto default_floor = fixture.user_context->initialize_generated_bootstrap_entity(
        default_entity, "TrainingAcademy", 2001);
    check(default_floor && !default_entity.is_new() &&
              fixture.user_context->next_id("School").value() == 2002,
          "A derive-only carrier keeps Entity defaults while reserving the canonical family floor");
    check(SqlIntentRedactions::field_policy(fixture.leaf(), "name") ==
                  SqlParameterLogPolicy::Masked &&
              SqlIntentRedactions::field_policy(fixture.leaf(), "password") ==
                  SqlParameterLogPolicy::Credential,
          "Descendants cannot weaken ancestor masks or credential classification");
}

void write_admission() {
    GlobalContext global;
    const auto config = Json::parse(global.memory_resource(), "{\"depth\":2}");
    Fixture fixture(global, *config, "off");
    check(fixture.user_context->ensure_schema().wait().is_ok(),
          "Prepare the joined write-admission fixture");
    unsigned statements = 0;
    sqlite3_trace_v2(
        fixture.connection.native_handle(),
        SQLITE_TRACE_STMT,
        [](unsigned, void* state, void*, void*) -> int {
            ++*static_cast<unsigned*>(state);
            return 0;
        },
        &statements);
    {
        DeleteCommand command(std::allocator_arg,
                              Allocator(fixture.memory),
                              fixture.leaf().name,
                              Value(fixture.memory, 1));
        command.hard_delete();
        const auto& result = fixture.service
                                 .mutate(fixture.memory,
                                         MutationRequest(std::allocator_arg,
                                                         Allocator(fixture.memory),
                                                         std::move(command),
                                                         "Verify joined write admission"))
                                 .wait();
        check(
            !result &&
                result.error().to_string(fixture.memory).find("require an explicit transaction") !=
                    String::npos,
            "Joined writes require an owning transaction before any physical statement");
        MutationRequest::Batch batch(fixture.memory);
        InsertCommand first(std::allocator_arg, Allocator(fixture.memory), "School");
        first.value("id", 999).value("version", 1);
        batch.emplace_back(std::move(first), "First ordinary batch write");
        DeleteCommand last(std::allocator_arg,
                           Allocator(fixture.memory),
                           fixture.leaf().name,
                           Value(fixture.memory, 1));
        last.hard_delete();
        batch.emplace_back(std::move(last), "Joined child requires a transaction");
        const auto& rejected =
            fixture.service
                .mutate(fixture.memory,
                        MutationRequest(std::allocator_arg,
                                        Allocator(fixture.memory),
                                        std::move(batch),
                                        "Preserve transaction admission inside a batch"))
                .wait();
        check(
            !rejected && statements == 1 &&
                rejected.error()
                        .to_string(fixture.memory)
                        .find("require an explicit transaction") != String::npos,
            "An unowned batch preserves source statement order; callers need a transaction for atomicity");
    }
    sqlite3_trace_v2(fixture.connection.native_handle(), 0, nullptr, nullptr);
}

void legacy() {
    GlobalContext global;
    const auto config =
        Json::parse(global.memory_resource(), "{\"depth\":2,\"columns\":\"legacy\"}");
    Fixture fixture(global, *config, "off");
    fixture.execute(fixture.dialect.compile_create_table(fixture.memory, fixture.leaf()));
    fixture.execute(
        "INSERT INTO training_academy_data(\"Legacy ID\",Revision,\"Legacy Name\") VALUES(7,1,'Legacy academy')");
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
        const auto& result = fixture.user_context->ensure_schema().wait();
        check(!result &&
                  result.error()
                          .to_string(fixture.memory)
                          .find("migrate flattened inherited storage explicitly") != String::npos,
              "A flattened inherited table needs an explicit migration");
        auto tables = fixture.provider.fetch_all_compact(
            fixture.memory,
            fixture.raw("SELECT count(*) AS n FROM sqlite_master WHERE type='table'"));
        auto rows = fixture.provider.fetch_all_compact(
            fixture.memory,
            fixture.raw(
                "SELECT Revision, \"Legacy Name\" AS name FROM training_academy_data WHERE \"Legacy ID\"=7"));
        check(tables && tables.value()[0].get("n")->try_i64() == 1 && rows &&
                  rows.value().size() == 1 && rows.value()[0].get("Revision")->try_i64() == 1 &&
                  rows.value()[0].get("name")->try_text() == "Legacy academy",
              "Repeated rejection leaves the old table, rows and versions untouched");
    }
}

class AliasDialect final : public SqlDialect {
public:
    DatabaseKind kind() const override {
        return DatabaseKind::Sqlite;
    }

    String quote_ident(Memory memory, std::string_view name) const override {
        return quote_identifier_if_needed(memory, name, '"');
    }

    String placeholder(Memory memory, std::size_t) const override {
        return String("?", memory);
    }

    String quote_result_alias(Memory memory, std::string_view alias) const override {
        String name("result_", memory);
        name.append(alias);
        return quote_ident(memory, name);
    }
};

void alias_spi() {
    GlobalContext global;
    const auto memory = global.memory_resource();
    auto& entity = global.make<EntityDescriptor>("School");
    entity.property("id", DataType::I64).id();
    entity.property("name", DataType::Text, "Legacy Name");
    entity.inheritance_child("Academy", "academy_data", "id");
    auto& dialect = global.make_resource<AliasDialect>();
    auto& query = global.make<SelectQuery>("School");
    query.project("name");
    const auto compiled = dialect.compile_select(memory, entity, query);
    check(
        compiled.sql.find("AS result_name") != String::npos &&
            compiled.sql.find("AS result__type_") != String::npos,
        "Logical result names and readonly subtype metadata dispatch through their own alias SPI");
}

void depth_budget() {
    GlobalContext global;
    const auto config = Json::parse(global.memory_resource(), "{\"depth\":63,\"hints\":false}");
    Fixture fixture(global, *config, "off");
    check(fixture.user_context->entity("Layer63")->inheritance_root().name == "School",
          "The maximum valid ancestry can be registered with default Context budgets");
    auto physical = physical_entity_descriptors(
        fixture.memory, std::array<const EntityDescriptor*, 1>{&fixture.leaf()});
    check(physical.size() == 64 && physical.back().properties.size() == 2,
          "All sixty-four physical tables retain only identity and declared fields");
    std::cout << "user_peak_bytes=" << fixture.user_context->allocation_stats().peak_bytes << '\n';
}

void hints() {
    GlobalContext global;
    const auto memory = global.memory_resource();
    auto& root = global.make<EntityDescriptor>("School");
    root.property("id", DataType::I64).id();
    root.property("version", DataType::I64).version();
    root.inheritance_child("O'Brien", "Legacy \"Academy\"", "Legacy \"ID\"");
    root.inheritance_child("College", "college_data", "id");
    auto& query = global.make<SelectQuery>("School");
    auto& dialect = global.make_resource<SqliteDialect>();
    const auto compiled = dialect.compile_select(memory, root, query);
    check(compiled.sql.find("'O''Brien'") != String::npos &&
              compiled.sql.find("\"Legacy \"\"Academy\"\"\"") != String::npos &&
              compiled.sql.find("__teaql_ambiguous_subtype__") != String::npos,
          "Subtype literals, quoted storage identifiers and ambiguity retain separate SQL roles");
    for (const auto malformed : {"empty_name",
                                 "empty_table",
                                 "empty_id",
                                 "self_name",
                                 "self_table",
                                 "repeated_name",
                                 "repeated_table"}) {
        EntityDescriptor entity(std::allocator_arg, Allocator(memory), root);
        auto& hint = entity.inheritance_children[1];
        if (malformed == std::string_view("empty_name")) {
            hint.name.clear();
        } else if (malformed == std::string_view("empty_table")) {
            hint.table_name.clear();
        } else if (malformed == std::string_view("empty_id")) {
            hint.id_column.clear();
        } else if (malformed == std::string_view("self_name")) {
            hint.name = entity.name;
        } else if (malformed == std::string_view("self_table")) {
            hint.table_name = entity.table_name;
        } else if (malformed == std::string_view("repeated_name")) {
            hint.name = entity.inheritance_children[0].name;
        } else {
            hint.table_name = entity.inheritance_children[0].table_name;
        }
        bool rejected = false;
        try {
            (void)dialect.compile_select(memory, entity, query);
        } catch (const SqlCompileError& error) {
            rejected = error.to_string(memory).find(
                           "invalid or repeated direct-subtype storage hint") != String::npos;
        }
        check(rejected, "Malformed subtype hints fail before SQLite execution");
    }
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        check(argc == 2, "Select one joined-inheritance foundation contract");
        const std::string_view name(argv[1]);
        if (name == "copies") {
            copies();
        } else if (name == "schema") {
            schema();
        } else if (name == "ids_privacy") {
            ids_and_privacy();
        } else if (name == "write_admission") {
            write_admission();
        } else if (name == "legacy") {
            legacy();
        } else if (name == "alias_spi") {
            alias_spi();
        } else if (name == "depth_budget") {
            depth_budget();
        } else if (name == "hints") {
            hints();
        } else {
            throw std::invalid_argument("Unknown joined-inheritance foundation contract");
        }
        std::cout << name << " passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
