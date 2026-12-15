#pragma once
#include <teaql/runtime/detail/query_results.hpp>
#include <teaql/core/request.hpp>
#include <teaql/runtime/detail/data_service/relation_facets.hpp>

namespace teaql::detail {
// Keep the bare source query separate from runtime option application.
inline void clear_generated_query_options(SelectQuery& query) {
    query.comment_text.reset();
    std::erase_if(query.trace_chain, [](const auto& node) {
        return node.kind == TraceKind::Comment;
    });
    query.raw_sql_text.reset();
    query.raw_sql_search_criteria.clear();
    query.dynamic_properties.clear();
    query.raw_projections.clear();
    query.relation_aggregates.clear();
    query.object_group_bys.clear();
    query.facets.clear();
    query.child_enhancements.clear();
}

inline SelectQuery capture_generated_core_query(const SelectQuery& source) {
    auto query = source.clone(source.memory_resource());
    clear_generated_query_options(query);
    return query;
}

// Rebuild builder state at a snapshot boundary, preserving the retained core API.
inline request::QuerySelection
capture_generated_selection(const SelectQuery& core,
                            const request::QueryOptions& origins,
                            std::span<const request::RelationFilter> filters,
                            std::span<const request::QuerySelection> children,
                            std::span<const request::RelationSelection> relations = {}) {
    auto r = core.memory_resource();
    request::QuerySelection selection(std::allocator_arg, Allocator(r), core);
    auto& query = selection.query;
    auto& options = selection.query_options;
    for (const auto& relation : relations) {
        selection.relation_selections.emplace_back(relation);
    }
    if (query.comment_text) {
        options.comment.emplace(*query.comment_text, r);
    }
    if (query.raw_sql_text) {
        options.raw_sql.emplace(*query.raw_sql_text, r);
    }
    options.raw_sql_search_criteria = std::move(query.raw_sql_search_criteria);
    for (const auto& property : query.dynamic_properties) {
        options.dynamic_properties.emplace_back(
            property.property_name,
            request::UnsafeRawSqlSegment::trusted(r, property.raw_sql_segment));
    }
    for (const auto& projection : query.raw_projections) {
        options.raw_projections.emplace_back(
            projection.property_name,
            request::UnsafeRawSqlSegment::trusted(r, projection.raw_sql_segment));
    }
    options.page_count_operation = clone_in(r, origins.page_count_operation);
    for (const auto& aggregate : origins.relation_aggregates) {
        options.relation_aggregates.emplace_back(aggregate);
    }
    for (const auto& group : origins.object_group_bys) {
        options.object_group_bys.emplace_back(group);
    }
    for (const auto& facet : query.facets) {
        options.facets.emplace_back(facet);
    }
    for (const auto& filter : filters) {
        selection.relation_filters.emplace_back(filter);
    }
    for (const auto& child : children) {
        selection.child_enhancements.emplace_back(child);
    }
    clear_generated_query_options(query);
    return selection;
}

template <Entity T, class E>
class GeneratedFacetListOperation {
public:
    using allocator_type = Allocator;
    using Error = DataServiceError<typename E::Error>;
    using Output = Result<SmartList<T>, Error>;
    using RowsOutput = Result<Vector<CompactRow>, Error>;
    using CountOutput = Result<std::uint64_t, Error>;
    using FacetOutput = Result<FacetResults, RuntimeError>;

    GeneratedFacetListOperation(std::allocator_arg_t,
                                Allocator a,
                                const EntityDataService<E>& service,
                                const PurposedSelectQuery& query,
                                const request::QueryOptions& options)
        : service_(std::allocator_arg, a, service), query_(std::allocator_arg, a, query),
          options_(std::allocator_arg, a, options) {
        if (options_.facets.empty()) {
            for (const auto& facet : query_.as_query().facets) {
                options_.facets.emplace_back(facet);
            }
        }
    }

    std::optional<Output> poll(WakeSignal& wake) {
        auto r = service_.memory_resource();
        if (!initialized_) {
            auto requested = query_.take_requested_list_count(options_);
            if (requested) {
                requested_count_.emplace(std::move(*requested));
            }
            query_.with_facet_diagnostics(options_);
            initialized_ = true;
        }
        if (requested_count_ && !query_.as_query().id_set_pagination && !count_) {
            auto result = poll_count(wake);
            if (!result) {
                return {};
            }
            if (!*result) {
                return Output::err(r, std::move(*result).error());
            }
            count_ = result->value();
        }
        if (!rows_) {
            const auto& body = query_.as_query();
            if (!body.group_by_fields.empty() || !body.object_group_bys.empty()) {
                return Output::err(
                    r,
                    Error::runtime(
                        r, RuntimeError::graph(r, "grouped projections require executeForRows")));
            }
            const auto poll_rows = [&]() -> std::optional<Output> {
                if (!body.aggregates.empty()) {
                    if (!scalar_) {
                        scalar_ = &service_.fetch_all(query_);
                    }
                    forwarding_.attach(scalar_->wake_signal(), wake);
                    if (!scalar_->poll()) {
                        return {};
                    }
                    forwarding_.reset();
                    auto result = scalar_->take_result();
                    scalar_ = nullptr;
                    if (!result) {
                        return Output::err(r, generated_query_error(r, result.error()));
                    }
                    rows_.emplace(std::allocator_arg, Allocator(r));
                    rows_->is_loaded = true;
                    if (!result.value().empty()) {
                        rows_->aggregations = std::move(result.value().front()).into_map(r);
                    }
                    return {};
                }
                if (!main_) {
                    main_ = &service_.template fetch_enhanced_entities_with_relation_aggregates<T>(
                        query_, body.relation_aggregates);
                }
                forwarding_.attach(main_->wake_signal(), wake);
                if (!main_->poll()) {
                    return {};
                }
                forwarding_.reset();
                auto result = main_->take_result();
                main_ = nullptr;
                if (!result) {
                    return Output::err(r, generated_query_error(r, result.error()));
                }
                rows_.emplace(std::move(result).value());
                return {};
            };
            if (auto outcome = poll_rows()) {
                return outcome;
            }
            if (!rows_) {
                return {};
            }
        }
        if (!facets_done_) {
            if (!options_.facets.empty()) {
                if (!facets_) {
                    const auto& context = EntityDataServiceAccess::context(service_);
                    auto& runtime = context.template make<EntityFacetRuntime<E>>(service_);
                    facets_ = &execute_facets(runtime, query_.as_query(), options_);
                }
                forwarding_.attach(facets_->wake_signal(), wake);
                if (!facets_->poll()) {
                    return {};
                }
                forwarding_.reset();
                auto result = facets_->take_result();
                facets_ = nullptr;
                if (!result) {
                    return Output::err(r, Error::runtime(r, std::move(result).error()));
                }
                request::attach_facets(*rows_, result.value());
            }
            facets_done_ = true;
        }
        if (requested_count_) {
            if (!count_) {
                count_ = rows_->total_count;
                if (!count_) {
                    auto result = poll_count(wake);
                    if (!result) {
                        return {};
                    }
                    if (!*result) {
                        return Output::err(r, std::move(*result).error());
                    }
                    count_ = result->value();
                }
            }
            rows_->total_count = count_;
            rows_->aggregations.insert_or_assign(String(requested_count_->first, r),
                                                 Value(r, *count_));
        }
        return Output::ok(r, std::move(*rows_));
    }

    void finish_and_wait() noexcept {
        forwarding_.reset();
    }

    void cancel_and_wait() noexcept {
        forwarding_.reset();
        if (main_) {
            main_->cancel();
        }
        if (scalar_) {
            scalar_->cancel();
        }
        if (count_rows_) {
            count_rows_->cancel();
        }
        if (facets_) {
            facets_->cancel();
        }
        main_ = nullptr;
        scalar_ = nullptr;
        count_rows_ = nullptr;
        facets_ = nullptr;
    }

private:
    std::optional<CountOutput> poll_count(WakeSignal& wake) {
        auto r = service_.memory_resource();
        if (!count_rows_) {
            count_rows_ = &service_.fetch_all(requested_count_->second);
        }
        forwarding_.attach(count_rows_->wake_signal(), wake);
        if (!count_rows_->poll()) {
            return {};
        }
        forwarding_.reset();
        auto result = count_rows_->take_result();
        count_rows_ = nullptr;
        if (!result) {
            return CountOutput::err(r, generated_query_error(r, result.error()));
        }
        if (!result.value().empty()) {
            if (const auto* value = result.value().front().get(requested_count_->first)) {
                if (auto number = value->try_u64()) {
                    return CountOutput::ok(r, *number);
                }
            }
        }
        return CountOutput::err(
            r, Error::runtime(r, RuntimeError::graph(r, "count result is missing or not numeric")));
    }

    EntityDataService<E> service_;
    PurposedSelectQuery query_;
    request::QueryOptions options_;
    std::optional<std::pair<String, PurposedSelectQuery>> requested_count_;
    std::optional<std::uint64_t> count_;
    std::optional<SmartList<T>> rows_;
    AsyncOperation<Output>* main_ = nullptr;
    AsyncOperation<RowsOutput>* scalar_ = nullptr;
    AsyncOperation<RowsOutput>* count_rows_ = nullptr;
    AsyncOperation<FacetOutput>* facets_ = nullptr;
    WakeSignal::Forward forwarding_;
    bool initialized_ = false, facets_done_ = false;
};

template <Entity T, class E>
auto& execute_generated_list_query(const EntityDataService<E>& service,
                                   const PurposedSelectQuery& query,
                                   const request::QueryOptions& options) {
    using State = GeneratedFacetListOperation<T, E>;
    return make_operation<typename State::Output, State>(
        service.memory_resource(), service, query, options);
}

template <Entity T, class E>
auto& execute_generated_list_query(const EntityDataService<E>& service,
                                   const PurposedSelectQuery& query) {
    request::QueryOptions options(std::allocator_arg, Allocator(service.memory_resource()));
    return execute_generated_list_query<T>(service, query, options);
}
}
