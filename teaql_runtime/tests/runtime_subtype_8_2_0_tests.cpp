#include "../../tests/support/runtime_subtype_8_2_0_fixture.hpp"
#include <teaql/runtime/generated_entity_json.hpp>
#include <iostream>

namespace {
using namespace runtime_subtype_fixture;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

RuntimeView view(Memory resource, std::string_view name = "Academy") {
    Value hint(resource, name);
    auto result = RuntimeView::from_compact_row(resource, row(resource, &hint));
    require(bool(result), "Known subtype must decode");
    return std::move(result).value();
}

void literals_and_copy() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto first = view(resource);
    auto second = view(resource);
    const auto issued = user_context->allocation_stats().issued_objects;
    for (std::size_t index = 0; index < 100; ++index) {
        first.runtime->set_loaded_runtime_type(*identities()[1]);
        require(first.runtimeType().data() == second.runtimeType().data(),
                "Views share program-lifetime subtype text");
        require(!first.runtime->loaded_runtime_type("Other"), "Identity is qualified by view");
    }
    require(user_context->allocation_stats().issued_objects == issued,
            "Tag access and installation allocate no ledger or object");
    require(first.dynamic_property("_type_") == nullptr && !first.row.get("_type_"),
            "Runtime carriers retain no subtype dictionary entry");
    require(first.runtime->current_change_set().changes().empty(),
            "Readonly identity does not become a business change");
    auto clone = detail::clone_in(resource, first);
    require(*clone.runtime == *first.runtime, "Clones retain equal identity and ledger");
    clone.runtime->set_loaded_runtime_type(*identities()[2]);
    require(!(*clone.runtime == *first.runtime), "Equality includes view identity");
    auto& retained = global.make<RuntimeView>(first);
    {
        auto mutation = detail::clone_in(resource, first);
        require(!std::move(mutation).into_values().fields.contains("_type_"),
                "Mutation fields exclude subtype metadata");
    }
    require(retained.runtimeType() == "Academy", "Explicit destination copy retains identity");
}

void composition() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto academy = view(resource);
    auto college = view(resource, "College");
    college.on_loaded(AnyRef(*academy.runtime));
    require(college.runtimeType() == "College" && academy.runtimeType() == "Academy",
            "Sharing a graph retains each view's own tag");
    *college.runtime = college.runtime->with_loaded_view_from(*academy.runtime);
    require(college.runtimeType() == "Academy", "Loaded-view replacement copies the tag");
    *college.runtime = EntityRuntimeState::fresh_with_shared_graph(resource, *academy.runtime);
    require(college.runtimeType() == "School", "Fresh graph views do not inherit a row tag");
    college.runtime->set_loaded_runtime_type(*identities()[2]);
    college.runtime->attach_runtime_state(*academy.runtime);
    require(college.runtimeType() == "College", "Ledger attachment retains receiver identity");
    *college.runtime = std::move(*college.runtime).with_shared_graph(*academy.runtime);
    require(college.runtimeType() == "College", "Move graph composition retains receiver tag");
}

void no_op_save() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    auto original = view(resource);
    auto graph = GraphNode(std::allocator_arg, Allocator(resource), "School");
    graph.values.fields = std::move(detail::clone_in(resource, original)).into_values().fields;
    auto saved = detail::decode_unchanged_ledger_entity<RuntimeView>(
        resource, std::move(graph), *original.runtime, std::nullopt, {});
    require(bool(saved) && saved.value().runtimeType() == "Academy",
            "No-op Save restores the input view tag before typed decoding");
    require(saved.value().runtime->current_change_set().changes().empty(),
            "No-op Save identity restoration does not create mutations");
    auto json = std::move(saved).value().into_json(resource);
    auto& object = std::get<Json::Object>(json.data);
    require(std::get<String>(object.at(String("_type_", resource)).data) == "Academy",
            "Presentation includes the restored readonly hint");
    auto other_owner = view(resource);
    other_owner.runtime->set_loaded_runtime_type(
        RuntimeSubtypeIdentity::literal<"Other", "Academy">());
    auto node = GraphNode(std::allocator_arg, Allocator(resource), "School");
    node.values.fields = std::move(detail::clone_in(resource, original)).into_values().fields;
    auto unchanged = detail::decode_unchanged_ledger_entity<RuntimeView>(
        resource, std::move(node), *other_owner.runtime, std::nullopt, {});
    require(bool(unchanged) && unchanged.value().runtimeType() == "School",
            "Another static view's tag cannot select the output subtype");

    EntityJsonTraversal traversal(std::allocator_arg, Allocator(resource));
    GeneratedEntityJson writer(resource, traversal, "School", &original, *original.runtime, 1);
    Record intent(resource);
    intent.emplace("_is_recovered", Value(resource, true));
    writer.dynamic(intent);
    auto presentation = writer.finish_values(nullptr);
    require(presentation && presentation->at(String("_type_", resource)).try_text() == "Academy" &&
                !presentation->contains("_is_recovered"),
            "The shared generated JSON owner includes readonly tags and excludes recovery intent");
    {
        GeneratedEntityJson repeated(
            resource, traversal, "School", &original, *original.runtime, 1);
        auto compact = repeated.finish_values(nullptr);
        require(compact && !compact->contains("_type_"),
                "A repeated presentation path does not expand a subtype hint");
    }
}

void destination_lifetime() {
    GlobalContext global;
    RuntimeView* retained = nullptr;
    {
        auto user_context = global.make_user_context();
        auto resource = user_context->memory_resource();
        {
            auto original = view(resource);
            retained = &global.make<RuntimeView>(original);
        }
        user_context->close();
        require(user_context->allocation_stats().live_objects == 0,
                "Source objects are destroyed at close");
    }
    require(retained->runtimeType() == "Academy" &&
                retained->row.get("name")->try_text() == "Parent view",
            "Explicit destination copy survives actual source deletion");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        const std::string_view contract = argc == 2 ? argv[1] : "";
        if (contract == "literals") {
            literals_and_copy();
        } else if (contract == "composition") {
            composition();
        } else if (contract == "no_op") {
            no_op_save();
        } else if (contract == "lifetime") {
            destination_lifetime();
        } else {
            throw std::invalid_argument("Unknown subtype contract");
        }
        std::cout << "Qualified readonly subtype contract: " << contract << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
