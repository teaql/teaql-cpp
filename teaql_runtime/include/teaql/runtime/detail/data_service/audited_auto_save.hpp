#pragma once
#include <teaql/runtime/detail/data_service/audited_save.hpp>
#include <teaql/runtime/detail/runtime_state_bridge.hpp>
#include <teaql/runtime/detail/save_restoration.hpp>
#include <teaql/runtime/detail/ledger_keys.hpp>
#include <teaql/runtime/operation_observation.hpp>

namespace teaql::detail {
template <Entity T, bool Ledger>
class AuditedAutomaticSave {
    using R = Result<T, RuntimeError>;

public:
    using allocator_type = Allocator;

    AuditedAutomaticSave(std::allocator_arg_t,
                         Allocator a,
                         const UserContext& context,
                         Audited<T> audited)
        : context_(context), audited_(std::in_place, std::allocator_arg, a, std::move(audited)),
          original_relations_(a.resource()) {
        if constexpr (Ledger) {
            static_assert(LedgerEntity<T>);
        }
    }

    std::optional<R> poll(WakeSignal& wake) {
        auto r = context_.memory_resource();
        if (!save_) {
            // Only the generic source entry samples metadata before applying audit.
            if constexpr (!Ledger) {
                (void)T::entity_descriptor(r);
            }
            auto entity = std::move(*audited_).into_entity();
            if constexpr (Ledger) {
                root_ = entity.entity_runtime_state();
            }
            if constexpr (!Ledger) {
                root_ = borrow_entity_runtime_state(entity);
                use_ledger_ = root_.has_value() || entity.has_pending_dynamic_mutations() ||
                              entity.dynamic_field_values();
                if (use_ledger_ && !root_) {
                    return fail(RuntimeError::graph(
                        r, "dynamic save requires the runtime mutation ledger carrier"));
                }
            }
            if (use_ledger_) {
                if (root_) {
                    if (auto error = EntityRuntimeAccess::first_composition_error(*root_)) {
                        String message("generated entity graph attachment failed before save: ", r);
                        message += error->to_string(r);
                        return fail(RuntimeError::graph(r, message));
                    }
                }
                if (root_ && root_->has_pending_dynamic_mutations()) {
                    auto provider = context_.dynamic_graph_provider();
                    if (!provider) {
                        return fail(std::move(provider).error());
                    }
                }
            }
            std::optional<LoadedSnapshot::Borrow> original_state;
            if (use_ledger_) {
                original_state = entity.loaded_state_snapshot();
                original_relations_ = loaded_relation_fields(entity);
            }
            auto node = extract_graph_node_from_entity(context_, std::move(entity));
            if (!node) {
                return fail(std::move(node).error());
            }
            if (!use_ledger_) {
                auto preflight =
                    preflight_graph(context_, node.value(), ObjectLocation::root(r), nullptr);
                if (!preflight) {
                    return fail(std::move(preflight).error());
                }
            }
            // Automatic ledger saving checks this before its ledger preflight;
            // plain AuditedSaveExt checks it after its ordinary preflight.
            auto saver = context_.template require_resource<DynGraphSaver>();
            if (!saver) {
                String message("no DynGraphSaver registered — did you call register_executor()? (",
                               r);
                message += saver.error().to_string(r);
                message += ')';
                return fail(RuntimeError::graph(r, message));
            }
            saver_.emplace(std::allocator_arg, Allocator(r), saver.value());
            if (use_ledger_) {
                if (root_) {
                    auto current = node.value().values.fields.find(std::string_view("id"));
                    Value missing(r, std::int64_t(0));
                    EntityKey root_key(
                        std::allocator_arg,
                        Allocator(r),
                        node.value().entity,
                        current == node.value().values.fields.end() ? missing : current->second);
                    auto cancelled = reject_cancelled_new_root(*root_, root_key);
                    if (!cancelled) {
                        return fail(std::move(cancelled).error());
                    }
                    auto changes = root_->current_change_set();
                    if (auto record = changes.changes().find(root_key);
                        record != changes.changes().end()) {
                        auto descriptor = context_.require_entity(node.value().entity);
                        if (!descriptor) {
                            return fail(std::move(descriptor).error());
                        }
                        auto storage =
                            storage_values_from_ledger(r, descriptor.value().get(), record->second);
                        if (!storage) {
                            return fail(std::move(storage).error());
                        }
                        for (const auto& [field, value] : storage.value().fields) {
                            node.value().values.fields.insert_or_assign(String(field, r),
                                                                        Value(r, value));
                        }
                    }
                    EntityRuntimeState::Keys visited(r);
                    visited.emplace(root_key);
                    auto hydrate =
                        hydrate_ledger_relations(context_, *root_, node.value(), visited);
                    if (!hydrate) {
                        return fail(std::move(hydrate).error());
                    }
                    auto restored = prepare_restored_changes(context_, *root_, node.value());
                    if (!restored) {
                        return fail(std::move(restored).error());
                    }
                    undo_.emplace(std::allocator_arg, Allocator(r), context_, *root_, node.value());
                    auto preflight =
                        preflight_graph(context_, node.value(), ObjectLocation::root(r), &*root_);
                    if (!preflight) {
                        return fail(std::move(preflight).error());
                    }
                    auto merge = merge_relation_mutations_into_root(context_, *root_, node.value());
                    if (!merge) {
                        return fail(std::move(merge).error());
                    }
                    restored = prepare_restored_changes(context_, *root_, node.value());
                    if (!restored) {
                        return fail(std::move(restored).error());
                    }
                    auto pending =
                        preflight_pending_dynamic_entities(context_, *root_, node.value());
                    if (!pending) {
                        return fail(std::move(pending).error());
                    }
                    auto captured = capture_ledger_trace_scopes(*root_, node.value());
                    if (!captured) {
                        return fail(std::move(captured).error());
                    }
                    bool dirty = !root_->current_change_set().is_empty() ||
                                 !root_->deleted_keys().empty() || !root_->new_keys().empty() ||
                                 !root_->recovered_keys().empty();
                    const auto prepare_record = [&]() -> std::optional<R> {
                        if (dirty) {
                            auto descriptor = context_.require_entity(node.value().entity);
                            if (!descriptor) {
                                return fail(std::move(descriptor).error());
                            }
                            preserve_ = can_preserve_loaded_relations(
                                *root_, root_key, descriptor.value().get());
                            save_ = &saver_->get().save_ledger_dyn(
                                context_, std::move(node).value(), *root_);
                            ledger_path_ = true;
                            return {};
                        }
                        if (graph_is_unchanged(node.value())) {
                            undo_->accept();
                            undo_.reset();
                            return decode_unchanged_ledger_entity<T>(r,
                                                                     std::move(node).value(),
                                                                     *root_,
                                                                     original_state,
                                                                     original_relations_);
                        }
                        return {};
                    };
                    if (auto outcome = prepare_record()) {
                        return outcome;
                    }
                }
                if (!save_) {
                    undo_.reset();
                    auto preflight =
                        preflight_graph(context_, node.value(), ObjectLocation::root(r), nullptr);
                    if (!preflight) {
                        return fail(std::move(preflight).error());
                    }
                }
            }
            if (!save_) {
                save_ = &saver_->get().save_graph_dyn(context_, std::move(node).value());
            }
        }
        forwarding_.attach(save_->wake_signal(), wake);
        auto* result = save_->poll();
        if (!result) {
            return {};
        }
        if (!*result) {
            return fail(clone_in(r, result->error()));
        }
        if (undo_) {
            undo_->accept();
            undo_.reset();
        }
        if (ledger_path_) {
            auto saved = save_->take_result();
            return decode_saved_ledger_entity<T>(
                r, std::move(saved).value(), *root_, preserve_, original_relations_);
        }
        auto values = result->value().values.into_map(r);
        CompactRow row(std::allocator_arg, Allocator(r), values);
        auto entity = ledger_path_ && preserve_
                          ? T::from_compact_row_with_context(r, std::move(row), AnyRef(*root_))
                          : T::from_compact_row(r, std::move(row));
        if (!entity) {
            return fail(RuntimeError::graph(r, entity.error().to_string(r)));
        }
        if (use_ledger_) {
            auto installed = install_saved_dynamic_fields(
                r, entity.value(), result->value().dynamic_fields.get());
            if (!installed) {
                return fail(std::move(installed).error());
            }
        }
        return R::ok(r, std::move(entity).value());
    }

    void finish_and_wait() noexcept {
        forwarding_.reset();
        save_ = nullptr;
        undo_.reset();
    }

    void cancel_and_wait() noexcept {
        forwarding_.reset();
        if (save_) {
            save_->cancel();
            save_ = nullptr;
        }
        undo_.reset();
    }

private:
    R fail(RuntimeError error) {
        if (undo_ && error.kind() == RuntimeError::Kind::AuditAfterCommit) {
            undo_->accept();
        }
        undo_.reset();
        return R::err(context_.memory_resource(), std::move(error));
    }

    const UserContext& context_;
    std::optional<Audited<T>> audited_;
    std::optional<EntityRuntimeState> root_;
    std::optional<ContextUndo> undo_;
    bool use_ledger_ = Ledger;
    std::optional<ResourceBorrow<const DynGraphSaver>> saver_;
    AsyncOperation<GraphSaveResult>* save_ = nullptr;
    bool preserve_ = false, ledger_path_ = false;
    Vector<String> original_relations_;
    WakeSignal::Forward forwarding_;
};
}

namespace teaql {
// Runtime extension trait adapter: core Audited remains independent of runtime.
template <teaql::Entity T>
struct AuditedSaveExt {
    using Entity = T;

    static AsyncOperation<Result<T, RuntimeError>>& save(Audited<T> audited,
                                                         const UserContext& context) {
        if constexpr (requires { T::generated_ledger_carrier; }) {
            static_assert(T::generated_ledger_carrier && LedgerEntity<T>);
            auto& child =
                make_operation<Result<T, RuntimeError>, detail::AuditedAutomaticSave<T, true>>(
                    context.memory_resource(), context, std::move(audited));
            auto& work = detail::with_graph_fix_scope(context, child);
            return context.observe_runtime_mutation_request(
                detail::MutationRequestEntityName<T>{context.memory_resource()}, work);
        }
        if constexpr (!(requires { T::generated_ledger_carrier; })) {
            auto& child =
                make_operation<Result<T, RuntimeError>, detail::AuditedAutomaticSave<T, false>>(
                    context.memory_resource(), context, std::move(audited));
            auto& work = detail::with_graph_fix_scope(context, child);
            return context.observe_runtime_mutation_request(
                detail::MutationRequestEntityName<T>{context.memory_resource()}, work);
        }
    }
};

template <LedgerEntity T>
AsyncOperation<Result<T, RuntimeError>>& save_audited_ledger_entity(Audited<T> audited,
                                                                    const UserContext& context) {
    using R = Result<T, RuntimeError>;
    auto& child = make_operation<R, detail::AuditedAutomaticSave<T, true>>(
        context.memory_resource(), context, std::move(audited));
    auto& work = detail::with_graph_fix_scope(context, child);
    return detail::defer_runtime_request_observation(
        context, true, detail::MutationRequestEntityName<T>{context.memory_resource()}, work);
}
}
