#pragma once
#include <teaql/core/request_intent.hpp>
#include <teaql/core/trace.hpp>
#include <teaql/memory/object_borrow.hpp>

namespace teaql {
enum class QueryOperationKind {
    NamedCount,
    Facet,
    RelationCount,
    RelationSelect,
    Aggregate,
    Pagination
};

class QueryOperation {
public:
    using allocator_type = Allocator;
    static QueryOperation create(Memory, QueryOperationKind, std::string_view native_method);
    static QueryOperation framework(Memory, QueryOperationKind);
    QueryOperation(std::allocator_arg_t, Allocator, const QueryOperation&);
    QueryOperation(std::allocator_arg_t, Allocator, QueryOperation&&);
    QueryOperation(const QueryOperation&) = delete;
    QueryOperation(QueryOperation&&) noexcept = default;
    QueryOperation& operator=(QueryOperation&&);
    QueryOperation& with_alias(std::string_view);
    QueryOperation& with_relation(std::string_view);
    QueryOperationKind kind() const noexcept;
    std::optional<std::string_view> method() const noexcept;
    std::optional<std::string_view> alias() const noexcept;
    std::optional<std::string_view> relation() const noexcept;
    String comment() const;
    Memory memory_resource() const noexcept;
    bool operator==(const QueryOperation&) const;

private:
    QueryOperation(Memory, QueryOperationKind);
    Memory memory_;
    QueryOperationKind kind_;
    std::optional<String> method_, alias_, relation_;
};

namespace detail {
struct QueryRequestHeader;
}

// A checked borrow of an immutable, Context-owned header. Copies in one Context
// share its identity. An explicit destination copy clones header data while
// preserving logical identities; it cannot keep the source Context alive.
class QueryRequestScope {
public:
    using allocator_type = Allocator;
    static QueryRequestScope root(Memory, std::string_view name, const QueryIntent&);
    QueryRequestScope(std::allocator_arg_t, Allocator, const QueryRequestScope&);
    QueryRequestScope(std::allocator_arg_t, Allocator, QueryRequestScope&&);
    QueryRequestScope(const QueryRequestScope&) = default;
    QueryRequestScope(QueryRequestScope&&) noexcept = default;
    QueryRequestScope& operator=(const QueryRequestScope&) = default;
    QueryRequestScope& operator=(QueryRequestScope&&) noexcept = default;
    const QueryRequestScope* parent_request() const;
    const QueryRequestScope& root_request() const;
    std::string_view request_name() const;
    std::string_view comment() const;
    std::string_view purpose() const;
    const QueryIntent& intent() const;
    const QueryOperation* operation() const;
    QueryRequestScope derive_operation(std::string_view name, const QueryOperation&) const;
    Result<QueryRequestScope, RequestIntentError> derive_helper(std::string_view name,
                                                                std::string_view comment) const;
    Result<QueryRequestScope, RequestIntentError>
    derive_child(std::string_view name, std::optional<std::string_view> comment = {}) const;
    TraceChain trace_chain() const;
    Memory memory_resource() const;
    bool operator==(const QueryRequestScope&) const;

private:
    friend struct QueryRequestTraceNode;
    explicit QueryRequestScope(ArenaBorrow<detail::QueryRequestHeader>);
    static ArenaBorrow<detail::QueryRequestHeader> copy_header(Memory, const QueryRequestScope&);
    std::uint64_t identity() const;
    ArenaBorrow<detail::QueryRequestHeader> header_;
};

struct QueryRequestTraceNode {
    using allocator_type = Allocator;
    std::size_t id;
    std::optional<std::size_t> parent_id;
    TraceKind kind;
    String name, detail;
    std::optional<String> method;
    QueryRequestTraceNode(std::allocator_arg_t,
                          Allocator,
                          std::size_t,
                          std::optional<std::size_t>,
                          TraceKind,
                          std::string_view,
                          std::string_view,
                          std::optional<std::string_view> = {});
    QueryRequestTraceNode(std::allocator_arg_t, Allocator, const QueryRequestTraceNode&);
    QueryRequestTraceNode(std::allocator_arg_t, Allocator, QueryRequestTraceNode&&);
    QueryRequestTraceNode(QueryRequestTraceNode&&) noexcept = default;
    QueryRequestTraceNode& operator=(QueryRequestTraceNode&&);
    Memory memory_resource() const noexcept;
    bool operator==(const QueryRequestTraceNode&) const = default;
    static Vector<QueryRequestTraceNode> from_scopes(Memory, std::span<const QueryRequestScope>);
    static Json to_json_value(Memory, std::span<const QueryRequestTraceNode>);
};

void write_debug(DebugWriter&, QueryOperationKind);
void write_debug(DebugWriter&, const QueryOperation&);
void write_debug(DebugWriter&, const QueryRequestScope&);
void write_debug(DebugWriter&, const QueryRequestTraceNode&);
}

namespace teaql::request_tree {
using ::teaql::QueryOperationKind;
using ::teaql::QueryOperation;
using ::teaql::QueryRequestScope;
using ::teaql::QueryRequestTraceNode;
}
