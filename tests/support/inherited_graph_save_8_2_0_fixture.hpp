#pragma once
#include <teaql/provider_sqlite/runtime_assembly.hpp>
#include <teaql/runtime/entity_query.hpp>
#include <teaql/runtime/entity_save.hpp>
#include <teaql/runtime/generated_entity_json.hpp>
#include <teaql/runtime/generated_checker.hpp>
#include <teaql/runtime/detail/ledger_keys.hpp>
#include <array>
#include <sqlite3.h>

namespace inherited_graph_save {
using namespace teaql;
using Executor = SqlDataServiceExecutor<MutationExecutorError, SqliteMutationExecutor>;

inline void require(bool value, std::string_view message) {
    if (!value) {
        throw std::runtime_error(std::string(message));
    }
}

template <class T, class E>
const T& checked(const Result<T, E>& result) {
    if (!result) {
        throw std::runtime_error(std::string(result.error().to_string(result.memory_resource())));
    }
    return result.value();
}

inline EntityDescriptor descriptor(Memory resource, unsigned kind) {
    constexpr std::string_view names[]{"Platform", "School", "Academy", "TrainingAcademy"};
    EntityDescriptor model(std::allocator_arg, Allocator(resource), names[kind]);
    if (kind > 1) {
        model.inherits(descriptor(resource, kind - 1));
        model.relation("platform", "Platform").local("platform_id").foreign("id");
    } else {
        model.property("id", DataType::U64).id();
        model.property("version", DataType::I64).version();
        model.property("name", DataType::Text).not_null();
        if (kind == 1) {
            model.property("platform_id", DataType::U64, "platform").not_null();
            model.relation("platform", "Platform").local("platform_id").foreign("id");
        } else {
            model.relation("school_list", "School").local("id").foreign("platform_id").to_many();
        }
    }
    if (kind == 1) {
        model.inheritance_child("Academy", "academy_data", "id");
    } else if (kind == 2) {
        model.property("campus_code", DataType::Text, "Legacy Campus Code").not_null();
        model.inheritance_child("TrainingAcademy", "training_academy_data", "id");
    } else if (kind == 3) {
        model.property("specialty", DataType::Text).not_null();
    }
    model.table(kind == 0   ? "platform_data"
                : kind == 1 ? "school_data"
                : kind == 2 ? "academy_data"
                            : "training_academy_data");
    // Match the retained model's declaration order for the shared fields.
    constexpr std::array order{"id", "name", "version", "campus_code", "specialty", "platform_id"};
    Vector<PropertyDescriptor> ordered(resource);
    for (auto name : order) {
        if (const auto* property = model.property_by_name(name)) {
            ordered.emplace_back(*property);
        }
    }
    require(ordered.size() == model.properties.size(),
            "Every fixture property has a declaration slot");
    model.properties.swap(ordered);
    model.mask_fields({});
    return model;
}

template <unsigned Kind>
struct Model : EntityDefaults<Model<Kind>> {
    using allocator_type = Allocator;
    static constexpr std::string_view ENTITY_NAME = Kind == 0   ? "Platform"
                                                    : Kind == 1 ? "School"
                                                    : Kind == 2 ? "Academy"
                                                                : "TrainingAcademy";
    Record scalars;
    FieldSet loaded;
    EntityRuntimeState runtime;

    Model(std::allocator_arg_t, Allocator allocator)
        : scalars(allocator.resource()), loaded(allocator.resource()),
          runtime(std::allocator_arg, allocator) {
        auto model = entity_descriptor(memory_resource());
        for (const auto& property : model.properties) {
            scalars.emplace(property.name, Value(memory_resource()));
            loaded.emplace(property.name);
        }
        scalars.insert_or_assign(String("id", memory_resource()),
                                 Value(memory_resource(), std::uint64_t(0)));
        scalars.insert_or_assign(String("version", memory_resource()),
                                 Value(memory_resource(), std::int64_t(0)));
    }

    Model(std::allocator_arg_t, Allocator allocator, const Model& other)
        : scalars(clone_record(allocator.resource(), other.scalars)),
          loaded(other.loaded, allocator.resource()),
          runtime(std::allocator_arg, allocator, other.runtime) {}

    Model(std::allocator_arg_t, Allocator allocator, Model&& other)
        : Model(detail::move_to(allocator.resource(), std::move(other))) {}

    Model(const Model&) = delete;
    Model(Model&&) noexcept = default;

    Model& operator=(Model&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return scalars.get_allocator().resource();
    }

    static EntityDescriptor entity_descriptor(Memory resource) {
        return descriptor(resource, Kind);
    }

    static auto identities() {
        if constexpr (Kind == 0) {
            return std::array{&RuntimeSubtypeIdentity::literal<"Platform", "Platform">(),
                              static_cast<const RuntimeSubtypeIdentity*>(nullptr)};
        } else if constexpr (Kind == 1) {
            return std::array{&RuntimeSubtypeIdentity::literal<"School", "School">(),
                              &RuntimeSubtypeIdentity::literal<"School", "Academy">()};
        } else if constexpr (Kind == 2) {
            return std::array{&RuntimeSubtypeIdentity::literal<"Academy", "Academy">(),
                              &RuntimeSubtypeIdentity::literal<"Academy", "TrainingAcademy">()};
        } else {
            return std::array{
                &RuntimeSubtypeIdentity::literal<"TrainingAcademy", "TrainingAcademy">(),
                static_cast<const RuntimeSubtypeIdentity*>(nullptr)};
        }
    }

    static Result<Model, EntityError> from_compact_row(Memory resource, CompactRow row) {
        using Output = Result<Model, EntityError>;
        auto known = identities();
        auto tag = decode_runtime_subtype(resource, row, ENTITY_NAME, known);
        if (!tag) {
            return Output::err(resource, std::move(tag).error());
        }
        Model model(std::allocator_arg, Allocator(resource));
        model.scalars = row.into_map(resource);
        model.scalars.erase(String("_type_", resource));
        model.loaded.clear();
        for (const auto& property : entity_descriptor(resource).properties) {
            if (row.contains_key(property.name)) {
                model.loaded.emplace(property.name);
            }
        }
        model.runtime.set_original_compact_row(ENTITY_NAME, row);
        if (tag.value()) {
            model.runtime.set_loaded_runtime_type(*tag.value());
        }
        return Output::ok(resource, std::move(model));
    }

    std::uint64_t id() const {
        auto it = scalars.find("id");
        return it == scalars.end() ? 0 : it->second.try_u64().value_or(0);
    }

    Value id_value() const {
        return Value(memory_resource(), id());
    }

    EntityKey key() const {
        return EntityKey(std::allocator_arg, Allocator(memory_resource()), ENTITY_NAME, id_value());
    }

    std::int64_t version() const {
        auto it = scalars.find("version");
        return it == scalars.end() ? 0 : it->second.try_i64().value_or(0);
    }

    std::string_view runtime_type() const {
        return runtime.loaded_runtime_type(ENTITY_NAME).value_or(ENTITY_NAME);
    }

    std::string_view runtimeType() const {
        return runtime_type();
    }

    Value current(std::string_view name) const {
        auto mutation_name = name == "platform_id" ? std::string_view("platform") : name;
        if (auto changed = runtime.get(key(), mutation_name)) {
            return std::move(*changed);
        }
        auto found = scalars.find(name);
        return found == scalars.end() ? Value(memory_resource())
                                      : Value(memory_resource(), found->second);
    }

    String name() const {
        auto value = current("name");
        return String(value.try_text().value_or(""), memory_resource());
    }

    String campusCode() const
        requires(Kind >= 2)
    {
        auto value = current("campus_code");
        return String(value.try_text().value_or(""), memory_resource());
    }

    void updateId(std::uint64_t value) {
        scalars.insert_or_assign(String("id", memory_resource()), Value(memory_resource(), value));
        runtime.set(key(), "id", Value(memory_resource(), value));
        loaded.emplace("id");
    }

    void updateName(std::string_view value) {
        runtime.set(key(), "name", Value(memory_resource(), value));
    }

    void updateCampusCode(std::string_view value)
        requires(Kind >= 2)
    {
        runtime.set(key(), "campus_code", Value(memory_resource(), value));
    }

    void updatePlatform(std::uint64_t value)
        requires(Kind >= 1)
    {
        runtime.set(key(), "platform", Value(memory_resource(), value));
    }

    void updateSpecialty(std::string_view value)
        requires(Kind == 3)
    {
        runtime.set(key(), "specialty", Value(memory_resource(), value));
    }

    void markToRecover() {
        runtime.mark_as_recover(key());
    }

    void markForDeletion() {
        runtime.mark_as_delete(key());
    }

    bool is_new() const {
        return runtime.is_new(key());
    }

    void mark_as_new() {
        runtime.mark_as_new(key());
    }

    bool is_marked_as_delete() const {
        return runtime.is_marked_as_delete(key());
    }

    bool is_marked_as_recover() const {
        return runtime.is_marked_as_recover(key());
    }

    bool is_field_loaded(std::string_view field) const {
        if constexpr (Kind == 0) {
            if (field == "school_list") {
                return runtime.template resolve_relation_list<Model<1>>(ENTITY_NAME, id(), field) !=
                       nullptr;
            }
        }
        return loaded.contains(field);
    }

    std::optional<FieldSet> dirty_fields() const {
        auto fields = runtime.changed_field_names(key());
        if (fields.empty()) {
            return std::nullopt;
        }
        return std::optional<FieldSet>(std::move(fields));
    }

    std::optional<EntitySnapshot> original_values() const {
        return runtime.original_snapshot();
    }

    std::optional<AnyRef> runtime_state_any() const& {
        return std::optional<AnyRef>(std::in_place, runtime);
    }

    std::optional<EntityRuntimeState> entity_runtime_state() const {
        return std::optional<EntityRuntimeState>(
            std::in_place, std::allocator_arg, Allocator(memory_resource()), runtime);
    }

    void set_comment(std::string_view reason) {
        runtime.set_comment(reason);
        runtime.set_entity_comment(key(), reason);
    }

    std::optional<String> get_comment() const {
        return runtime.get_entity_comment(key());
    }

    void on_loaded(AnyRef source) {
        if (const auto* root = source.get<EntityRuntimeState>()) {
            runtime = std::move(runtime).with_shared_graph(*root);
        }
    }

    void set_checker_loaded_fields(FieldSet fields) {
        loaded = std::move(fields);
    }

    void set_checker_dirty_fields(FieldSet fields, const MutationValues& changes) {
        for (const auto& name : fields) {
            if (auto it = changes.fields.find(name); it != changes.fields.end()) {
                runtime.set(key(), name, it->second);
            }
        }
    }

    template <LedgerEntity T>
    LedgerCompositionResult includePendingMutationsFrom(const T& child) const {
        return LedgerEntityDefaults<Model>::compose(*this, child);
    }

    RelationHandle<SmartList<Model<1>>> schoolList() const
        requires(Kind == 0)
    {
        return runtime.template relation_list<Model<1>>(ENTITY_NAME, id(), "school_list");
    }

    MutationValues into_values() && {
        auto resource = memory_resource();
        MutationValues output(resource);
        for (const auto& [name, value] : scalars) {
            if (!name.starts_with('_')) {
                output.fields.emplace(name, current(name));
            }
        }
        if (auto dirty = dirty_fields()) {
            Value::List fields(resource);
            for (const auto& name : *dirty) {
                fields.emplace_back(name);
            }
            output.fields.emplace("_dirty_fields", Value(resource, std::move(fields)));
        }
        if (is_new()) {
            output.fields.emplace("_is_new", Value(resource, true));
        }
        if (is_marked_as_delete()) {
            output.fields.emplace("_is_deleted", Value(resource, true));
        }
        if (is_marked_as_recover()) {
            output.fields.emplace("_is_recovered", Value(resource, true));
        }
        if (auto reason = get_comment()) {
            output.fields.emplace("_comment", Value(resource, *reason));
        }
        if constexpr (Kind == 0) {
            if (const auto* schools = runtime.template resolve_relation_list<Model<1>>(
                    ENTITY_NAME, id(), "school_list")) {
                auto copy = detail::clone_in(resource, *schools);
                if (auto value = std::move(copy).into_value()) {
                    output.fields.emplace("school_list", std::move(*value));
                }
            }
        }
        return output;
    }
};

using Platform = Model<0>;
using School = Model<1>;
using Academy = Model<2>;
using TrainingAcademy = Model<3>;
static_assert(LedgerEntity<Platform> && IdentifiableEntity<School> && LedgerEntity<Academy>);

class query_factory {
    ContextBinding binding_;

public:
    explicit query_factory(UserContext& user_context) : binding_(user_context) {}

    EntityQuery<Platform, Executor> platforms() const {
        return EntityQuery<Platform, Executor>(binding_.get());
    }

    EntityQuery<School, Executor> schools(bool minimal = false) const {
        return EntityQuery<School, Executor>(binding_.get(), minimal);
    }

    EntityQuery<Academy, Executor> academies(bool minimal = false) const {
        return EntityQuery<Academy, Executor>(binding_.get(), minimal);
    }

    EntityQuery<TrainingAcademy, Executor> trainingAcademies() const {
        return EntityQuery<TrainingAcademy, Executor>(binding_.get());
    }
};

struct Evidence {
    using allocator_type = Allocator;
    Vector<MutationPlan> plans;
    Vector<RawAuditEvent> audits;
    Vector<String> checkers;
    bool deny = false;
    sqlite3* handle = nullptr;

    Evidence(std::allocator_arg_t, Allocator a)
        : plans(a.resource()), audits(a.resource()), checkers(a.resource()) {}
};

struct Policy final : MutationPolicy {
    Evidence& evidence;

    explicit Policy(Evidence& value) : evidence(value) {}

    MutationPolicyIdentity identity(Memory r) const override {
        return MutationPolicyIdentity(
            std::allocator_arg, Allocator(r), "inheritance_policy", "1", "local");
    }

    MutationDecision review(Memory r, const UserContext&, const MutationPlan& plan) const override {
        evidence.plans.emplace_back(plan);
        return evidence.deny
                   ? MutationDecision::deny(r, "INHERITED_SAVE_DENIED", "Inherited Save denied", {})
                   : MutationDecision::allow(r);
    }
};

struct Sink final : RawAuditEventSink {
    Evidence& evidence;

    explicit Sink(Evidence& value) : evidence(value) {}

    Result<std::monostate, RuntimeError>
    on_event(Memory r, const UserContext&, const RawAuditEvent& event) const override {
        require(sqlite3_get_autocommit(evidence.handle) != 0,
                "Audits are delivered after SQLite commit");
        evidence.audits.emplace_back(event);
        return Result<std::monostate, RuntimeError>::ok(r, {});
    }
};

template <unsigned Kind>
struct ModelChecker final : TypedChecker<Model<Kind>> {
    Evidence& evidence;

    explicit ModelChecker(Evidence& value) : evidence(value) {}

    bool separate_fix_and_check() const override {
        return true;
    }

    void fix_typed(const UserContext&,
                   Model<Kind>& value,
                   CheckObjectStatus,
                   const ObjectLocation&,
                   CheckResults&) const override {
        evidence.checkers.emplace_back(Model<Kind>::ENTITY_NAME);
        if (value.name() == "FIX") {
            value.updateName("Fixed inherited name");
        }
    }

    void check_typed(const UserContext&,
                     const Model<Kind>& value,
                     CheckObjectStatus status,
                     const ObjectLocation& location,
                     CheckResults& results,
                     bool effective) const override {
        if (effective) {
            auto descriptor = Model<Kind>::entity_descriptor(value.memory_resource());
            // The generated checker validates reference slots before scalar slots.
            for (auto name : {"id", "platform_id", "name", "version", "campus_code", "specialty"}) {
                const auto* property = descriptor.property_by_name(name);
                if (!property) {
                    continue;
                }
                auto mapped = detail::canonical_field_from_storage(
                    value.memory_resource(), descriptor, property->name);
                const auto& canonical = checked(mapped);
                GeneratedFieldChecks::require_loaded(
                    value.is_field_loaded(property->name), status, canonical, location, results);
            }
            if (value.name() == "REJECT") {
                GeneratedCheckerLogic::required(false, "name", location, results);
            }
        }
    }

    void check_and_fix_typed(const UserContext& user_context,
                             Model<Kind>& value,
                             CheckObjectStatus status,
                             const ObjectLocation& location,
                             CheckResults& results) const override {
        const bool eligible =
            status == CheckObjectStatus::Create || value.dirty_fields().has_value();
        if (eligible) {
            fix_typed(user_context, value, status, location, results);
        }
        check_typed(user_context, value, status, location, results, eligible);
    }
};

struct Fixture {
    GlobalContext global;
    decltype(global.make_user_context()) user_context = global.make_user_context();
    Memory resource = user_context->memory_resource();
    SqliteConnection& connection = user_context->make_resource<SqliteConnection>();
    Evidence& evidence = user_context->make<Evidence>();
    RuntimeModule& module = user_context->make<RuntimeModule>();

    Fixture() {
        user_context->disable_sql_log();
        module.entity<Platform>().entity<School>().entity<Academy>().entity<TrainingAcademy>();
        auto register_checker = [&]<unsigned Kind>() {
            auto& logic = user_context->make_resource<ModelChecker<Kind>>(evidence);
            auto& adapter = user_context->make<TypedEntityChecker<Model<Kind>, ModelChecker<Kind>>>(
                *user_context, logic);
            module.checker(*user_context, adapter);
        };
        register_checker.template operator()<0>();
        register_checker.template operator()<1>();
        register_checker.template operator()<2>();
        register_checker.template operator()<3>();
        module.apply_to(*user_context);
        auto& transport = user_context->make<SqliteMutationExecutor>(connection);
        auto& dialect = user_context->make_resource<SqliteDialect>();
        auto& executor = user_context->make<Executor>(
            dialect, transport, module.metadata, user_context->make<SqlExecutorState>());
        user_context->register_executor(*user_context, executor);
        use_sqlite_provider(*user_context, *user_context, transport);
        auto& policy = user_context->make_resource<Policy>(evidence);
        auto* owner = &detail::resource_arena(resource);
        auto registry = user_context->make_ref<FunctionMutationPolicyRegistry>(
            [&policy, owner](Memory destination,
                             std::string_view) -> std::optional<MutationPolicyBorrow> {
                return MutationPolicyBorrow(
                    std::allocator_arg, Allocator(destination), policy, *owner);
            });
        user_context->set_mutation_policy_registry(registry);
        evidence.handle = connection.native_handle();
        checked(user_context->ensure_schema().wait());
        user_context->set_event_sink(*user_context, user_context->make_resource<Sink>(evidence));
        clear();
    }

    void clear() {
        evidence.plans.clear();
        evidence.audits.clear();
        evidence.checkers.clear();
    }

    void sql(const char* text) {
        require(sqlite3_exec(connection.native_handle(), text, nullptr, nullptr, nullptr) ==
                    SQLITE_OK,
                sqlite3_errmsg(connection.native_handle()));
    }

    std::int64_t scalar(const char* text) const {
        sqlite3_stmt* statement = nullptr;
        require(sqlite3_prepare_v2(connection.native_handle(), text, -1, &statement, nullptr) ==
                    SQLITE_OK,
                "Prepare independent storage oracle");
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> cleanup(statement,
                                                                           sqlite3_finalize);
        require(sqlite3_step(statement) == SQLITE_ROW, "Read independent storage oracle");
        return sqlite3_column_int64(statement, 0);
    }

    template <Entity T>
    bool exists(std::uint64_t id) {
        auto query = EntityQuery<T, Executor>(*user_context);
        const auto& result = query.whereEqual("id", id)
                                 .limit(1)
                                 .comment("Check ordinary inherited visibility")
                                 .purpose("Distinguish tombstones from visible rows")
                                 .executeForOne(*user_context)
                                 .wait();
        return checked(result).has_value();
    }

    template <Entity T>
    T save(const T& model, std::string_view reason = "Verify governed inherited graph Save") {
        auto copy = detail::clone_in(resource, model);
        auto audited = std::move(copy).audit_as(reason);
        return detail::clone_in(
            resource, checked(AuditedSaveExt<T>::save(std::move(audited), *user_context).wait()));
    }

    template <Entity T>
    T load(std::uint64_t id, bool deleted = false, bool minimal = false, bool relations = false) {
        auto query = EntityQuery<T, Executor>(*user_context, minimal);
        if (deleted) {
            query.deletedRowsOnly();
        }
        if (minimal) {
            query.select("name");
        }
        if (relations) {
            query.selectRelation("school_list");
        }
        query.whereEqual("id", id).limit(1);
        const auto& result = query.comment("Load an inherited typed view")
                                 .purpose("Verify graph Save and authoritative root versions")
                                 .executeForOne(*user_context)
                                 .wait();
        const auto& value = checked(result);
        require(value.has_value(), "The requested typed view exists");
        return detail::clone_in(resource, *value);
    }

    Platform platform() {
        auto Q = user_context->queries<query_factory>();
        auto query = Q.platforms()
                         .comment("Create the graph root")
                         .purpose("Own the inherited child relation");
        auto& model = query.newEntity(*user_context);
        model.updateName("Platform");
        return save(model);
    }

    Academy academy(std::uint64_t platform) {
        auto Q = user_context->queries<query_factory>();
        auto query = Q.academies()
                         .comment("Create a natural inherited child")
                         .purpose("Require automatic ancestor storage");
        auto& model = query.newEntity(*user_context);
        model.updateName("Inherited academy");
        model.updateCampusCode("NORTH");
        model.updatePlatform(platform);
        return save(model);
    }
};
}
