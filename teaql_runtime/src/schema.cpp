#include <teaql/runtime/context.hpp>
#include <teaql/runtime/dynamic_fields.hpp>
#include <teaql/runtime/module.hpp>
#include <teaql/runtime/detail/entity_json.hpp>

namespace teaql {
namespace detail {
bool is_generated_schema_bootstrap(const UserContext& context) {
    context.ensure_open();
    return context.global_.generated_schema_bootstrap_;
}

class SchemaOperation {
public:
    using allocator_type = Allocator;

    SchemaOperation(std::allocator_arg_t, Allocator a, const UserContext& context)
        : resource_(a.resource()), context_(context) {
        ++context_.pending_schema_operations_;
    }

    std::optional<RuntimeSchemaResult> poll(WakeSignal& wake) {
        if (phase_ == Phase::Provider) {
            if (!child_) {
                if (!context_.schema_provider_) {
                    return RuntimeSchemaResult::err(
                        resource_, RuntimeError::schema(resource_, "missing schema provider"));
                }
                child_ = &context_.schema_provider_->get().ensure_schema(context_, invocation_);
                check_child();
            }
            auto result = poll_child(wake);
            if (!result) {
                return {};
            }
            if (!*result) {
                return result;
            }
            phase_ = Phase::Dynamic;
        }
        if (phase_ == Phase::Dynamic) {
            if (!dynamic_child_ && context_.get_resource<DynamicFieldsProvider>()) {
                dynamic_child_ = &context_.ensure_dynamic_fields_schema();
            }
            if (dynamic_child_) {
                forwarding_.attach(dynamic_child_->wake_signal(), wake);
                auto* result = dynamic_child_->poll();
                if (!result) {
                    return {};
                }
                forwarding_.reset();
                dynamic_child_ = nullptr;
                if (!*result) {
                    return RuntimeSchemaResult::err(
                        resource_, RuntimeError::dynamic_field(resource_, result->error()));
                }
            }
            phase_ = Phase::Business;
        }
        if (phase_ == Phase::Business) {
            if (auto* service = context_.get_resource<BusinessIdSchemaService>()) {
                auto result = service->ensure_schema(resource_, context_);
                if (!result) {
                    return RuntimeSchemaResult::err(
                        resource_,
                        RuntimeError::schema(resource_, result.error().to_string(resource_)));
                }
            }
            phase_ = Phase::Bootstrap;
        }
        Scope scope(context_.global_.generated_schema_bootstrap_);
        while (context_.generated_schema_bootstraps_ &&
               index_ < context_.generated_schema_bootstraps_->size()) {
            if (!child_) {
                child_ = &context_.generated_schema_bootstraps_->at(index_)(context_);
                check_child();
            }
            auto result = poll_child(wake);
            if (!result) {
                // Children register after the outer operation. Run this parent
                // first at Context close so all descendant cancellation happens
                // inside the same dynamic scope as Rust TaskLocalFuture::drop.
                closing_.attach(resource_arena(resource_), this, [](void* p) noexcept {
                    static_cast<SchemaOperation*>(p)->cancel_and_wait();
                });
                return {};
            }
            if (!*result) {
                return result;
            }
            ++index_;
        }
        return RuntimeSchemaResult::ok(resource_, {});
    }

    void finish_and_wait() noexcept {
        closing_.reset();
        forwarding_.reset();
        child_ = nullptr;
        dynamic_child_ = nullptr;
        release_borrow();
    }

    void cancel_and_wait() noexcept {
        closing_.reset();
        forwarding_.reset();
        if (dynamic_child_) {
            dynamic_child_->cancel();
            dynamic_child_ = nullptr;
        }
        if (child_) {
            const auto apply_schema = [&]() {
                if (phase_ == Phase::Bootstrap) {
                    Scope scope(context_.global_.generated_schema_bootstrap_);
                    child_->cancel();
                    return;
                }
                child_->cancel();
            };
            apply_schema();
            child_ = nullptr;
        }
        release_borrow();
    }

private:
    struct Scope {
        bool& active;
        bool previous;

        explicit Scope(bool& active) : active(active), previous(active) {
            active = true;
        }

        ~Scope() {
            active = previous;
        }
    };
    enum class Phase { Provider, Dynamic, Business, Bootstrap };

    void check_child() {
        if (child_->memory_resource() != resource_) {
            child_->cancel();
            child_ = nullptr;
            throw std::invalid_argument("Schema operation must belong to its UserContext");
        }
    }

    std::optional<RuntimeSchemaResult> poll_child(WakeSignal& wake) {
        forwarding_.attach(child_->wake_signal(), wake);
        auto* result = child_->poll();
        if (!result) {
            return {};
        }
        auto copy = clone_in(resource_, *result);
        forwarding_.reset();
        child_ = nullptr;
        return copy;
    }

    void release_borrow() noexcept {
        if (borrowed_) {
            --context_.pending_schema_operations_;
            borrowed_ = false;
        }
    }

    bool borrowed_ = true;
    SchemaInvocation invocation_;
    Memory resource_;
    const UserContext& context_;
    Phase phase_ = Phase::Provider;
    AsyncOperation<RuntimeSchemaResult>* child_ = nullptr;
    DynamicStorageFuture<std::monostate>* dynamic_child_ = nullptr;
    std::size_t index_ = 0;
    WakeSignal::Forward forwarding_;
    Arena::Quiescence closing_;
};
}

AsyncOperation<RuntimeSchemaResult>& UserContext::ensure_schema() const {
    ensure_open();
    return make_operation<RuntimeSchemaResult, detail::SchemaOperation>(memory_resource(), *this);
}

UserContext& UserContext::with_module(const RuntimeModule& module) & {
    module.apply_to(*this);
    return *this;
}

void RuntimeModule::apply_to(UserContext& context) const {
    context.ensure_mutable();
    auto& metadata_copy = context.make<InMemoryMetadataStore>(metadata);
    auto& entities_copy = context.make<InMemoryEntityRegistry>(entities_);
    auto& behaviors = context.make<InMemoryEntityDataServiceBehaviorRegistry>(behaviors_);
    auto& decoders = context.make<InMemoryEntityGraphDecoderRegistry>(graph_decoders_);
    auto& checkers = context.make<InMemoryCheckerRegistry>(checkers_);
    for (const auto& [entity, install] : checker_factories_) {
        install(context, checkers);
    }
    for (const auto& [entity, install] : behavior_factories_) {
        install(context, behaviors, entity);
    }
    auto& sinks = context.make<InMemoryRawAuditEventSink>(event_sinks_);
    auto& callbacks = context.make<Vector<GeneratedSchemaBootstrap>>(bootstraps_);
    auto& initial = context.make<Vector<GraphNode>>(initial_graphs_);
    auto& roots = context.make<Vector<GraphNode>>(root_graphs_);
    context.set_metadata(context, metadata_copy);
    context.set_entity_registry(context, entities_copy);
    context.set_event_sink(context, sinks);
    context.set_entity_data_service_behavior_registry(context, behaviors);
    context.set_checker_registry(context, checkers);
    context.graph_decoders_ = &decoders;
    context.initial_graphs_ = &initial;
    context.root_graphs_ = &roots;
    context.generated_schema_bootstraps_ = &callbacks;
    if (entity_json_model_) {
        const auto& source = *entity_json_model_;
        const auto& schemas = source.schemas_.get();
        auto& destination = detail::ContextArena::from_memory(context.memory_resource());
        auto& origin = detail::ContextArena::from_memory(schemas.memory_resource());
        const auto register_model = [&]() {
            if (origin.can_lend_to(destination)) {
                entity_json::Model borrow(context.memory_resource(), schemas, source.limits_);
                auto& installed = context.make<entity_json::Model>(std::move(borrow));
                context.insert_resource(context, installed);
                return;
            }
            auto& installed = context.make<entity_json::Model>(source);
            context.insert_resource(context, installed);
        };
        register_model();
    }
    if (checker_presentation_model_) {
        auto& installed =
            context.make<checker_messages::CheckerPresentationModel>(*checker_presentation_model_);
        context.set_checker_presentation_model(context, installed);
    }
    if (language_) {
        context.set_language(*language_);
    }
}

std::unique_ptr<UserContext> RuntimeModule::into_context(GlobalContext& global) const {
    auto context = global.make_user_context();
    apply_to(*context);
    return context;
}
}
