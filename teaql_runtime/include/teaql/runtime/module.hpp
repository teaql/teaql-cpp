#pragma once
#include <teaql/runtime/registry.hpp>
#include <teaql/runtime/schema.hpp>
#include <teaql/runtime/event.hpp>
#include <teaql/runtime/graph.hpp>
#include <teaql/runtime/behavior.hpp>
#include <teaql/runtime/entity_graph_decoder.hpp>
#include <teaql/runtime/language.hpp>
#include <teaql/runtime/checker.hpp>
#include <teaql/runtime/entity_json.hpp>
#include <teaql/runtime/checker_messages.hpp>
#include <teaql/runtime/context.hpp>

namespace teaql {
class GlobalContext;

// Registries preserve their
// independent responsibilities, including entity-name versus descriptor-name keys.
class RuntimeModule {
public:
    using allocator_type = Allocator;
    InMemoryMetadataStore metadata;

    RuntimeModule(std::allocator_arg_t, Allocator a)
        : metadata(std::allocator_arg, a), entities_(std::allocator_arg, a),
          behaviors_(std::allocator_arg, a), graph_decoders_(std::allocator_arg, a),
          checkers_(std::allocator_arg, a), event_sinks_(std::allocator_arg, a),
          checker_factories_(a.resource()), behavior_factories_(a.resource()),
          initial_graphs_(a.resource()), root_graphs_(a.resource()), bootstraps_(a.resource()) {}

    RuntimeModule(std::allocator_arg_t, Allocator a, const RuntimeModule& other)
        : metadata(std::allocator_arg, a, other.metadata),
          entities_(std::allocator_arg, a, other.entities_),
          behaviors_(std::allocator_arg, a, other.behaviors_),
          graph_decoders_(std::allocator_arg, a, other.graph_decoders_),
          checkers_(std::allocator_arg, a, other.checkers_),
          event_sinks_(std::allocator_arg, a, other.event_sinks_),
          checker_factories_(other.checker_factories_, a.resource()),
          behavior_factories_(other.behavior_factories_, a.resource()),
          initial_graphs_(other.initial_graphs_, a.resource()),
          root_graphs_(other.root_graphs_, a.resource()),
          bootstraps_(other.bootstraps_, a.resource()), language_(other.language_),
          entity_json_model_(detail::clone_in(a.resource(), other.entity_json_model_)),
          checker_presentation_model_(
              detail::clone_in(a.resource(), other.checker_presentation_model_)) {}

    RuntimeModule(const RuntimeModule&) = delete;

    Memory memory_resource() const noexcept {
        return metadata.memory_resource();
    }

    RuntimeModule& language(Language value) & {
        language_ = value;
        return *this;
    }

    template <class Owner, class C>
        requires std::derived_from<C, Checker>
    RuntimeModule& checker(Owner& origin, C& value) & {
        checkers_.register_checker(origin, value);
        erase_checker_factories();
        return *this;
    }

    template <class C>
        requires std::derived_from<C, Checker>
    RuntimeModule& checker(const UserContext& context, Ref<C> value) & {
        checkers_.register_checker(context, value);
        erase_checker_factories();
        return *this;
    }

    template <Entity T, class C>
        requires std::derived_from<C, TypedChecker<T>>
    RuntimeModule& checker_factory() & {
        auto descriptor = T::entity_descriptor(memory_resource());
        auto install = +[](UserContext& user_context, InMemoryCheckerRegistry& registry) {
            auto& checker = user_context.make<C>();
            auto& adapter = user_context.make<TypedEntityChecker<T, C>>(user_context, checker);
            registry.register_checker(user_context, adapter);
        };
        checker_factories_.insert_or_assign(String(descriptor.name, memory_resource()), install);
        checkers_.remove_checker(descriptor.name);
        return *this;
    }

    template <IdentifiableEntity T>
    RuntimeModule& entity() & {
        descriptor(T::entity_descriptor(memory_resource()));
        graph_decoders_.register_entity<T>();
        return *this;
    }

    template <IdentifiableEntity T, class Owner, class B>
        requires std::derived_from<B, EntityDataServiceBehavior>
    RuntimeModule& entity_with_behavior(Owner& owner, B& behavior) & {
        auto value = T::entity_descriptor(memory_resource());
        behaviors_.register_behavior(value.name, owner, behavior);
        erase_factory(behavior_factories_, value.name);
        descriptor(std::move(value));
        graph_decoders_.register_entity<T>();
        return *this;
    }

    template <class Owner, class B>
        requires std::derived_from<B, EntityDataServiceBehavior>
    RuntimeModule& behavior(std::string_view entity, Owner& owner, B& value) & {
        behaviors_.register_behavior(entity, owner, value);
        erase_factory(behavior_factories_, entity);
        return *this;
    }

    template <IdentifiableEntity T, class B>
        requires std::derived_from<B, EntityDataServiceBehavior>
    RuntimeModule& entity_with_behavior_factory() & {
        auto descriptor = T::entity_descriptor(memory_resource());
        auto install = +[](UserContext& user_context,
                           InMemoryEntityDataServiceBehaviorRegistry& registry,
                           std::string_view entity) {
            auto& behavior = user_context.make<B>();
            registry.register_behavior(entity, user_context, behavior);
        };
        behavior_factories_.insert_or_assign(String(descriptor.name, memory_resource()), install);
        behaviors_.remove_behavior(descriptor.name);
        return entity<T>();
    }

    RuntimeModule& descriptor(EntityDescriptor value) & {
        entities_.register_entity(value.name);
        metadata.register_entity(std::move(value));
        return *this;
    }

    RuntimeModule& generated_schema_bootstrap(GeneratedSchemaBootstrap callback) & {
        if (!callback) {
            throw std::invalid_argument("Schema bootstrap callback is required");
        }
        bootstraps_.push_back(callback);
        return *this;
    }

    template <class Owner, class T>
        requires std::derived_from<T, RawAuditEventSink>
    RuntimeModule& event_sink(Owner& origin, T& sink) & {
        event_sinks_.register_sink(origin, sink);
        return *this;
    }

    RuntimeModule& initial_graph(const GraphNode& graph) & {
        initial_graphs_.emplace_back(graph);
        return *this;
    }

    RuntimeModule& initial_graphs(std::span<const GraphNode> graphs) & {
        for (const auto& graph : graphs) {
            initial_graphs_.emplace_back(graph);
        }
        return *this;
    }

    RuntimeModule& root_graph(const GraphNode& graph) & {
        root_graphs_.emplace_back(graph);
        return *this;
    }

    RuntimeModule& root_graphs(std::span<const GraphNode> graphs) & {
        for (const auto& graph : graphs) {
            root_graphs_.emplace_back(graph);
        }
        return *this;
    }

    void apply_to(UserContext&) const;
    std::unique_ptr<UserContext> into_context(GlobalContext&) const;

    RuntimeModule& entity_json_model(const entity_json::Model& model) & {
        entity_json_model_.emplace(std::allocator_arg, Allocator(memory_resource()), model);
        return *this;
    }

    RuntimeModule&
    checker_presentation_model(const checker_messages::CheckerPresentationModel& model) & {
        checker_presentation_model_.emplace(
            std::allocator_arg, Allocator(memory_resource()), model);
        return *this;
    }

private:
    void erase_checker_factories() {
        std::erase_if(checker_factories_, [this](const auto& entry) {
            return checkers_.contains_checker(entry.first);
        });
    }

    static void erase_factory(auto& factories, std::string_view entity) {
        auto found = factories.find(entity);
        if (found != factories.end()) {
            factories.erase(found);
        }
    }

    using CheckerFactory = void (*)(UserContext&, InMemoryCheckerRegistry&);
    using BehaviorFactory = void (*)(UserContext&,
                                     InMemoryEntityDataServiceBehaviorRegistry&,
                                     std::string_view);
    InMemoryEntityRegistry entities_;
    InMemoryEntityDataServiceBehaviorRegistry behaviors_;
    InMemoryEntityGraphDecoderRegistry graph_decoders_;
    InMemoryCheckerRegistry checkers_;
    InMemoryRawAuditEventSink event_sinks_;
    std::pmr::map<String, CheckerFactory, std::less<>> checker_factories_;
    std::pmr::map<String, BehaviorFactory, std::less<>> behavior_factories_;
    Vector<GraphNode> initial_graphs_, root_graphs_;
    Vector<GeneratedSchemaBootstrap> bootstraps_;
    std::optional<Language> language_;
    std::optional<entity_json::Model> entity_json_model_;
    std::optional<checker_messages::CheckerPresentationModel> checker_presentation_model_;
};
}
