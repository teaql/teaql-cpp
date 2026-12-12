#pragma once
#include <teaql/core/entity.hpp>
#include <teaql/runtime/check_result.hpp>
#include <teaql/memory/object_borrow.hpp>
#include <array>

namespace teaql {
class UserContext;
class RuntimeModule;
}

namespace teaql::entity_json {
struct Kind {
    using allocator_type = Allocator;
    enum class Type {
        Id,
        Version,
        Integer,
        Long,
        Float,
        Double,
        Decimal,
        Text,
        Boolean,
        Date,
        Time,
        DateTime,
        Json,
        Reference,
        One,
        Many
    };
    Type type;
    String target;
    String detail_key;

    Kind(Memory r, Type type, std::string_view target = {}, std::string_view detail_key = {})
        : type(type), target(target, r), detail_key(detail_key, r) {}

    Kind(Memory r, const Kind& value) : Kind(r, value.type, value.target, value.detail_key) {}

    Kind(Memory r, Kind&& value) : Kind(r, std::as_const(value)) {}

    template <class... Args>
    Kind(std::allocator_arg_t, Allocator a, Args&&... args)
        : Kind(a.resource(), std::forward<Args>(args)...) {}

    Kind(const Kind&) = delete;
    Kind(Kind&&) noexcept = default;

    Kind& operator=(Kind&& value) {
        return teaql::detail::assign_scoped(*this, std::move(value));
    }

    Memory memory_resource() const {
        return target.get_allocator().resource();
    }

    std::string_view description() const;
};

struct Field {
    using allocator_type = Allocator;
    String canonical;
    String record;
    Kind kind;
    bool is_nullable = false;

    Field(Memory r, std::string_view canonical, std::string_view record, Kind kind)
        : canonical(canonical, r), record(record, r), kind(r, std::move(kind)) {}

    Field(Memory r, const Field& value)
        : canonical(value.canonical, r), record(value.record, r), kind(r, value.kind),
          is_nullable(value.is_nullable) {}

    Field(Memory r, Field&& value) : Field(r, std::as_const(value)) {}

    template <class... Args>
    Field(std::allocator_arg_t, Allocator a, Args&&... args)
        : Field(a.resource(), std::forward<Args>(args)...) {}

    Field(const Field&) = delete;
    Field(Field&&) noexcept = default;

    Field& operator=(Field&& value) {
        return teaql::detail::assign_scoped(*this, std::move(value));
    }

    Field& nullable(bool value) & {
        is_nullable = value;
        return *this;
    }

    Field&& nullable(bool value) && {
        is_nullable = value;
        return std::move(*this);
    }

    Memory memory_resource() const {
        return canonical.get_allocator().resource();
    }
};

struct Definition {
    using allocator_type = Allocator;
    String name;
    // Exact source KSML element name. The optional object binding authenticates this
    // value, which can differ from the generated runtime lookup name.
    String ksml_type;
    Vector<Field> fields;

    Definition(Memory r,
               std::string_view name,
               std::span<const Field> fields,
               std::string_view ksml_type = {})
        : name(name, r), ksml_type(ksml_type, r), fields(r) {
        this->fields.reserve(fields.size());
        for (const auto& field : fields) {
            this->fields.emplace_back(field);
        }
    }

    Definition(Memory r, const Definition& value)
        : Definition(r, value.name, value.fields, value.ksml_type) {}

    Definition(Memory r, Definition&& value) : Definition(r, std::as_const(value)) {}

    template <class... Args>
    Definition(std::allocator_arg_t, Allocator a, Args&&... args)
        : Definition(a.resource(), std::forward<Args>(args)...) {}

    Definition(const Definition&) = delete;
    Definition(Definition&&) noexcept = default;

    Definition& operator=(Definition&& value) {
        return teaql::detail::assign_scoped(*this, std::move(value));
    }

    Memory memory_resource() const {
        return name.get_allocator().resource();
    }
};

struct Limits {
    std::size_t max_bytes = 16 * 1024 * 1024;
    std::size_t max_depth = 64;
    std::size_t max_nodes = 100'000;
    bool operator==(const Limits&) const = default;
};

struct Error {
    using allocator_type = Allocator;
    String code;
    ObjectLocation location;
    String instance_path;
    std::optional<String> expected_kind;

    Error(Memory,
          std::string_view code,
          const ObjectLocation&,
          std::string_view path,
          std::optional<std::string_view> expected = {});
    Error(Memory, const Error&);
    Error(Memory, Error&&);

    template <class... Args>
    Error(std::allocator_arg_t, Allocator a, Args&&... args)
        : Error(a.resource(), std::forward<Args>(args)...) {}

    Error(const Error&) = delete;
    Error(Error&&) noexcept = default;

    Error& operator=(Error&& value) {
        return teaql::detail::assign_scoped(*this, std::move(value));
    }

    Memory memory_resource() const {
        return code.get_allocator().resource();
    }

    Json to_wire(Memory) const;
    String to_string(Memory) const;
};

namespace detail {
struct ModelSchemas;
struct ModelAccess;

// Synchronous callbacks may not reclaim their input, schema or output arenas.
class CallbackGuard {
public:
    CallbackGuard(Memory, Memory, Memory, Memory schema = nullptr);

private:
    std::array<Arena::Quiescence, 4> scopes_;
};
}

class Model {
public:
    using allocator_type = Allocator;
    static Result<Model, Error> create(Memory, std::span<const Definition>);
    Model(std::allocator_arg_t, Allocator, const Model&);

    Model(std::allocator_arg_t, Allocator a, Model&& value)
        : Model(std::allocator_arg, a, std::as_const(value)) {}

    // Ordinary wrappers remain checked borrows; copying does not extend Context life.
    Model(const Model&) = default;
    Model(Model&&) noexcept = default;
    Model& operator=(const Model&);

    Model& operator=(Model&& value) {
        return *this = std::as_const(value);
    }

    Memory memory_resource() const;
    Result<Model, Error> with_limits(Limits) const;

    // Shared kernel entries used by the typed facade; storage keys remain model-owned.
    Result<String, Error> encode_values(Memory destination,
                                        std::string_view entity,
                                        const Record&,
                                        JsonFieldNamingProfile) const;
    Result<Json, Error> decode_values(Memory destination,
                                      std::string_view entity,
                                      std::string_view payload,
                                      JsonFieldNamingProfile,
                                      bool many = false) const;

    template <Entity T>
    Result<String, Error>
    serialize(Memory destination, const T& entity, JsonFieldNamingProfile profile) const {
        using Output = Result<String, Error>;
        detail::CallbackGuard guard(
            destination, memory_resource(), entity.memory_resource(), schema_memory_resource());
        auto traversal =
            EntityJsonTraversal::for_strict_wire(destination, limits_.max_depth, limits_.max_nodes);
        std::optional<Record> record;
        if constexpr (requires { entity.borrowed_json_values(destination, traversal); }) {
            record = entity.borrowed_json_values(destination, traversal);
        }
        if (auto error = traversal.failure()) {
            const auto code = *error == EntityJsonTraversalError::Cycle   ? "WIRE_ENTITY_CYCLE"
                              : *error == EntityJsonTraversalError::Limit ? "WIRE_JSON_LIMIT"
                                                                          : "WIRE_FIELD_COLLISION";
            return Output::err(destination,
                               Error(destination, code, ObjectLocation::root(destination), ""));
        }
        if (!record) {
            return Output::err(destination,
                               Error(destination,
                                     "WIRE_ENTITY_CARRIER_REQUIRED",
                                     ObjectLocation::root(destination),
                                     ""));
        }
        return encode_values(destination, T::ENTITY_NAME, *record, profile);
    }

    template <Entity T>
    Result<T, Error> deserialize(const UserContext& user_context,
                                 std::string_view payload,
                                 JsonFieldNamingProfile) const;
    template <Entity T>
    Result<Vector<T>, Error> deserialize_many(const UserContext& user_context,
                                              std::string_view payload,
                                              JsonFieldNamingProfile) const;

private:
    friend struct detail::ModelAccess;
    friend class teaql::RuntimeModule;
    Model(Memory, const detail::ModelSchemas&, Limits = {});
    Memory schema_memory_resource() const;
    ArenaBorrow<detail::ModelSchemas> schemas_;
    Limits limits_;
};
}
