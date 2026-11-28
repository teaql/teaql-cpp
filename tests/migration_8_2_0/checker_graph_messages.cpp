#include <teaql/runtime.hpp>
#include <iostream>

using namespace teaql;
using namespace teaql::checker_messages;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

struct SelectedEntry : EntityDefaults<SelectedEntry> {
    using allocator_type = Allocator;
    static constexpr std::string_view ENTITY_NAME = "Entry";
    Memory resource;
    std::uint64_t identity;

    SelectedEntry(std::allocator_arg_t, Allocator a, std::uint64_t identity)
        : resource(a.resource()), identity(identity) {}

    SelectedEntry(std::allocator_arg_t, Allocator a, const SelectedEntry& other)
        : SelectedEntry(std::allocator_arg, a, other.identity) {}

    Memory memory_resource() const {
        return resource;
    }

    static EntityDescriptor entity_descriptor(Memory r) {
        EntityDescriptor result(std::allocator_arg, Allocator(r), ENTITY_NAME);
        result.property("id", DataType::U64).id();
        return result;
    }

    static Result<SelectedEntry, EntityError> from_compact_row(Memory r, CompactRow row) {
        return Result<SelectedEntry, EntityError>::ok(
            r, SelectedEntry(std::allocator_arg, Allocator(r), row.get("id")->try_u64().value()));
    }

    MutationValues into_values() && {
        MutationValues result(resource);
        result.insert("id", Value(resource, identity));
        return result;
    }

    Value id_value() const {
        return Value(resource, identity);
    }
};

struct OnceChecker final : Checker {
    using allocator_type = Allocator;
    unsigned& calls;

    OnceChecker(std::allocator_arg_t, Allocator, unsigned& calls) : calls(calls) {}

    std::string_view entity() const override {
        return "Entry";
    }

    void check_and_fix(const UserContext&,
                       EntityValues&,
                       const ObjectLocation& location,
                       CheckResults& results) const override {
        ++calls;
        auto r = results.get_allocator().resource();
        auto field = teaql::detail::clone_in(r, location);
        field.member("name");
        results.emplace_back(CheckResult::required(r, std::move(field))
                                 .with_source_instance_path("/originalInput/entryName"));
    }
};

void selected_locations() {
    for (auto selection : {"descending", "sparse", "forward", "absent"}) {
        GlobalContext global;
        auto user_context = global.make_user_context();
        auto r = user_context->memory_resource();
        auto& metadata = user_context->make<InMemoryMetadataStore>();
        metadata.register_entity(EntityDescriptor(std::allocator_arg, Allocator(r), "Catalog"));
        auto entry = SelectedEntry::entity_descriptor(r);
        entry.property("name", DataType::Text);
        metadata.register_entity(std::move(entry));
        user_context->set_metadata(*user_context, metadata);
        unsigned calls = 0;
        auto& checker = user_context->make<OnceChecker>(calls);
        auto& registry = user_context->make<InMemoryCheckerRegistry>();
        registry.register_checker(*user_context, checker);
        user_context->set_checker_registry(*user_context, registry);
        auto model = CheckerPresentationModel::from_json(r, R"json({
            "schema":"teaql.checker-model/v1","revision":"selected-location-v1","entities":{
              "Catalog":{"labels":{"en":"catalog"},"fields":[
                {"name":"entry_list","targetType":"Entry","labels":{"en":"entry"}},
                {"name":"selected_entry","targetType":"Entry","labels":{"en":"selected entry"}}]},
              "Entry":{"labels":{"en":"entry"},"fields":[{"name":"name","labels":{"en":"name"}}]}}}
        )json");
        check(bool(model), "The selected-view presentation model must parse");
        user_context->set_checker_presentation_model(
            *user_context, user_context->make<CheckerPresentationModel>(model.value()));
        auto& root = user_context->make<EntityRuntimeState>();
        EntityGraphBuilder graph(std::allocator_arg, Allocator(r));
        std::string_view selected = selection;
        if (selected == "descending" || selected == "sparse") {
            SmartList<SelectedEntry> entries(std::allocator_arg, Allocator(r));
            if (selected == "sparse") {
                entries.data.emplace_back(30);
            }
            entries.data.emplace_back(20);
            entries.data.emplace_back(10);
            graph.install_typed_relation_list("Catalog", 1, "entry_list", std::move(entries));
        } else if (selected == "forward") {
            graph.install_typed_relation_option(
                "Catalog",
                1,
                "selected_entry",
                std::optional<SelectedEntry>(std::in_place, std::allocator_arg, Allocator(r), 10));
        }
        check(bool(root.freeze_graph(std::move(graph))), "The selected graph freezes once");
        GraphNode node(std::allocator_arg, Allocator(r), "Catalog");
        node.operation = GraphOperation::Reference;
        node.value("id", std::uint64_t{1});
        GraphNode child(std::allocator_arg, Allocator(r), "Entry");
        child.value("id", std::uint64_t{10}).value("name", "unchanged");
        node.relation("entry_list", child);
        auto result =
            teaql::detail::preflight_graph(*user_context, node, ObjectLocation::root(r), &root);
        check(!result && result.error().kind() == RuntimeError::Kind::Check &&
                  result.error().check_results().size() == 1 && calls == 1,
              "Selected paths never replay customer Checker or Fix");
        const auto& finding = result.error().check_results()[0];
        auto expected_path = selected == "descending" ? "entry_list[1].name"
                             : selected == "sparse"   ? "entry_list[2].name"
                             : selected == "forward"  ? "selected_entry.name"
                                                      : "entry_list[0].name";
        auto expected_message = selected == "descending" ? "The name of the 2nd entry is required."
                                : selected == "sparse"   ? "The name of the 3rd entry is required."
                                : selected == "forward"
                                    ? "The name of the selected entry is required."
                                    : "The name of the 1st entry is required.";
        check(finding.location.model_path(r) == expected_path &&
                  finding.message == expected_message && finding.entity_type == "Entry" &&
                  finding.source_instance_path == "/originalInput/entryName" &&
                  root.current_change_set().is_empty(),
              "Graph presentation preserves selected positions, provenance and immutable edges");
        CheckResults independent(r);
        independent.emplace_back(CheckResult::required(r, ObjectLocation::root(r)));
        user_context->translate_check_results(independent);
        check(*independent[0].message ==
                  "The current object is required.\nLocation: current object",
              "An independent validation cannot inherit the completed graph origin");
    }
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    selected_locations();
    std::cout << "Selected graph message locations and origin scopes verified\n";
}
