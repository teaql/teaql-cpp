#include <teaql/core/request_tree.hpp>
#include <teaql/core/query_debug.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <teaql/core/detail/debug.hpp>
#include <map>

namespace teaql {
namespace {
constexpr std::string_view operation_names[]{
    "NamedCount", "Facet", "RelationCount", "RelationSelect", "Aggregate", "Pagination"};
constexpr std::string_view operation_labels[]{
    "named-count", "facet", "relation-count", "relation-select", "aggregate", "pagination"};

std::size_t operation_index(QueryOperationKind kind) {
    auto index = static_cast<std::size_t>(kind);
    if (index >= std::size(operation_names)) {
        throw std::invalid_argument("Invalid query operation kind");
    }
    return index;
}

std::optional<std::string_view> view(const std::optional<String>& value) {
    return value ? std::optional<std::string_view>(*value) : std::nullopt;
}

Arena& arena(Memory memory) {
    auto* owner = dynamic_cast<Arena*>(memory);
    if (!owner) {
        throw std::invalid_argument("Request scopes require an explicit Context arena");
    }
    owner->check_thread();
    return *owner;
}
}

QueryOperation::QueryOperation(Memory memory, QueryOperationKind kind)
    : memory_(memory), kind_(kind) {
    (void)operation_index(kind);
}

QueryOperation
QueryOperation::create(Memory memory, QueryOperationKind kind, std::string_view method) {
    bool valid = !method.empty();
    for (std::size_t index = 0; index < method.size(); ++index) {
        const auto byte = static_cast<unsigned char>(method[index]);
        valid &= byte == '_' || (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') ||
                 (index > 0 && byte >= '0' && byte <= '9');
    }
    if (!valid) {
        throw std::invalid_argument(
            "QUERY_OPERATION_INVALID: native method must be an ASCII identifier");
    }
    QueryOperation result(memory, kind);
    result.method_.emplace(method, memory);
    return result;
}

QueryOperation QueryOperation::framework(Memory memory, QueryOperationKind kind) {
    return QueryOperation(memory, kind);
}

QueryOperation::QueryOperation(std::allocator_arg_t, Allocator a, const QueryOperation& source)
    : memory_(a.resource()), kind_(source.kind_),
      method_(detail::clone_in(a.resource(), source.method_)),
      alias_(detail::clone_in(a.resource(), source.alias_)),
      relation_(detail::clone_in(a.resource(), source.relation_)) {}

QueryOperation::QueryOperation(std::allocator_arg_t, Allocator a, QueryOperation&& source)
    : QueryOperation(detail::move_to(a.resource(), std::move(source))) {}

QueryOperation& QueryOperation::operator=(QueryOperation&& source) {
    return detail::assign_scoped(*this, std::move(source));
}

QueryOperation& QueryOperation::with_alias(std::string_view value) {
    String copy(value, memory_);
    alias_.emplace(std::move(copy));
    return *this;
}

QueryOperation& QueryOperation::with_relation(std::string_view value) {
    String copy(value, memory_);
    relation_.emplace(std::move(copy));
    return *this;
}

QueryOperationKind QueryOperation::kind() const noexcept {
    return kind_;
}

std::optional<std::string_view> QueryOperation::method() const noexcept {
    return view(method_);
}

std::optional<std::string_view> QueryOperation::alias() const noexcept {
    return view(alias_);
}

std::optional<std::string_view> QueryOperation::relation() const noexcept {
    return view(relation_);
}

Memory QueryOperation::memory_resource() const noexcept {
    return memory_;
}

bool QueryOperation::operator==(const QueryOperation& other) const {
    return kind_ == other.kind_ && method_ == other.method_ && alias_ == other.alias_ &&
           relation_ == other.relation_;
}

String QueryOperation::comment() const {
    if (method_) {
        String result(*method_, memory_);
        result += '(';
        const auto append_alias = [&]() {
            if (alias_) {
                result += detail::debug_text(memory_, *alias_);
                return;
            }
            if (kind_ == QueryOperationKind::RelationSelect) {
                result += "...";
            }
        };
        append_alias();
        result += ')';
        return result;
    }
    String result("framework: ", memory_);
    result += operation_labels[operation_index(kind_)];
    if (relation_) {
        result += ' ';
        result += *relation_;
    }
    if (alias_) {
        result += ' ';
        result += detail::debug_text(memory_, *alias_);
    }
    return result;
}

namespace detail {
struct QueryRequestHeader {
    using allocator_type = Allocator;
    std::optional<QueryRequestScope> parent;
    String name, comment;
    ArenaBorrow<QueryIntent> intent;
    std::optional<QueryOperation> operation;
    std::uint64_t identity = 0;

    QueryRequestHeader(std::allocator_arg_t,
                       Allocator a,
                       std::optional<QueryRequestScope> parent,
                       std::string_view name,
                       std::string_view comment,
                       const ArenaBorrow<QueryIntent>& intent,
                       const QueryOperation* operation)
        : parent(std::move(parent)), name(name, a.resource()), comment(comment, a.resource()),
          intent(std::allocator_arg, a, intent) {
        if (operation) {
            this->operation.emplace(std::allocator_arg, a, *operation);
        }
    }

    Memory memory_resource() const {
        return name.get_allocator().resource();
    }
};
}

namespace {
ArenaBorrow<detail::QueryRequestHeader> header(Memory memory,
                                               std::optional<QueryRequestScope> parent,
                                               std::string_view name,
                                               std::string_view comment,
                                               const ArenaBorrow<QueryIntent>& intent,
                                               const QueryOperation* operation,
                                               std::uint64_t identity = 0) {
    auto value = arena(memory).make_with_identity<detail::QueryRequestHeader>(
        std::move(parent), name, comment, intent, operation);
    value.object.identity = identity ? identity : value.identity;
    return ArenaBorrow<detail::QueryRequestHeader>(
        std::allocator_arg, Allocator(memory), value.object);
}
}

QueryRequestScope::QueryRequestScope(ArenaBorrow<detail::QueryRequestHeader> header)
    : header_(std::move(header)) {}

QueryRequestScope
QueryRequestScope::root(Memory memory, std::string_view name, const QueryIntent& intent) {
    intent.require_valid();
    auto& value = arena(memory).make<QueryIntent>(intent);
    ArenaBorrow<QueryIntent> borrowed(std::allocator_arg, Allocator(memory), value);
    return QueryRequestScope(header(memory, {}, name, intent.comment(), borrowed, nullptr));
}

ArenaBorrow<detail::QueryRequestHeader>
QueryRequestScope::copy_header(Memory destination, const QueryRequestScope& source) {
    if (destination == source.memory_resource()) {
        return source.header_;
    }
    Vector<const detail::QueryRequestHeader*> ancestry(destination);
    const QueryRequestScope* current = &source;
    while (current) {
        ancestry.push_back(&current->header_.get());
        current = current->parent_request();
    }
    auto& copied_intent = arena(destination).make<QueryIntent>(source.intent());
    ArenaBorrow<QueryIntent> intent(std::allocator_arg, Allocator(destination), copied_intent);
    std::optional<QueryRequestScope> parent;
    for (auto iterator = ancestry.rbegin(); iterator != ancestry.rend(); ++iterator) {
        const auto& value = **iterator;
        auto copied = header(destination,
                             parent,
                             value.name,
                             value.comment,
                             intent,
                             value.operation ? &*value.operation : nullptr,
                             value.identity);
        parent.emplace(QueryRequestScope(std::move(copied)));
    }
    return parent->header_;
}

QueryRequestScope::QueryRequestScope(std::allocator_arg_t,
                                     Allocator a,
                                     const QueryRequestScope& source)
    : header_(copy_header(a.resource(), source)) {}

QueryRequestScope::QueryRequestScope(std::allocator_arg_t, Allocator a, QueryRequestScope&& source)
    : QueryRequestScope(std::allocator_arg, a, std::as_const(source)) {}

const QueryRequestScope* QueryRequestScope::parent_request() const {
    const auto& parent = header_.get().parent;
    return parent ? &*parent : nullptr;
}

const QueryRequestScope& QueryRequestScope::root_request() const {
    const auto* current = this;
    while (const auto* parent = current->parent_request()) {
        current = parent;
    }
    return *current;
}

std::string_view QueryRequestScope::request_name() const {
    return header_.get().name;
}

std::string_view QueryRequestScope::comment() const {
    return header_.get().comment;
}

std::string_view QueryRequestScope::purpose() const {
    return intent().purpose();
}

const QueryIntent& QueryRequestScope::intent() const {
    return header_.get().intent.get();
}

const QueryOperation* QueryRequestScope::operation() const {
    const auto& operation = header_.get().operation;
    return operation ? &*operation : nullptr;
}

Memory QueryRequestScope::memory_resource() const {
    return header_.memory_resource();
}

std::uint64_t QueryRequestScope::identity() const {
    return header_.get().identity;
}

bool QueryRequestScope::operator==(const QueryRequestScope& other) const {
    return identity() == other.identity();
}

QueryRequestScope QueryRequestScope::derive_operation(std::string_view name,
                                                      const QueryOperation& operation) const {
    auto memory = memory_resource();
    return QueryRequestScope(
        header(memory, *this, name, operation.comment(), header_.get().intent, &operation));
}

Result<QueryRequestScope, RequestIntentError>
QueryRequestScope::derive_helper(std::string_view name, std::string_view comment) const {
    auto memory = memory_resource();
    using Output = Result<QueryRequestScope, RequestIntentError>;
    auto trimmed = comment;
    detail::trim(trimmed);
    if (trimmed.empty()) {
        return Output::err(
            memory,
            RequestIntentError(
                std::allocator_arg, Allocator(memory), RequestKind::Query, "comment"));
    }
    return Output::ok(
        memory,
        QueryRequestScope(header(memory, *this, name, comment, header_.get().intent, nullptr)));
}

Result<QueryRequestScope, RequestIntentError>
QueryRequestScope::derive_child(std::string_view name,
                                std::optional<std::string_view> comment) const {
    if (comment) {
        return derive_helper(name, *comment);
    }
    String text("load ", memory_resource());
    text += name;
    return derive_helper(name, text);
}

TraceChain QueryRequestScope::trace_chain() const {
    TraceChain result(memory_resource());
    auto* current = this;
    while (current) {
        result.emplace_back(TraceKind::Comment, current->request_name(), current->comment());
        current = current->parent_request();
    }
    result.emplace_back(TraceKind::Purpose, root_request().request_name(), purpose());
    std::reverse(result.begin(), result.end());
    return result;
}

QueryRequestTraceNode::QueryRequestTraceNode(std::allocator_arg_t,
                                             Allocator a,
                                             std::size_t id,
                                             std::optional<std::size_t> parent_id,
                                             TraceKind kind,
                                             std::string_view name,
                                             std::string_view detail,
                                             std::optional<std::string_view> method)
    : id(id), parent_id(parent_id), kind(kind), name(name, a.resource()),
      detail(detail, a.resource()) {
    if (method) {
        this->method.emplace(*method, a.resource());
    }
}

QueryRequestTraceNode::QueryRequestTraceNode(std::allocator_arg_t,
                                             Allocator a,
                                             const QueryRequestTraceNode& source)
    : QueryRequestTraceNode(std::allocator_arg,
                            a,
                            source.id,
                            source.parent_id,
                            source.kind,
                            source.name,
                            source.detail,
                            view(source.method)) {}

QueryRequestTraceNode::QueryRequestTraceNode(std::allocator_arg_t,
                                             Allocator a,
                                             QueryRequestTraceNode&& source)
    : QueryRequestTraceNode(detail::move_to(a.resource(), std::move(source))) {}

QueryRequestTraceNode& QueryRequestTraceNode::operator=(QueryRequestTraceNode&& source) {
    return detail::assign_scoped(*this, std::move(source));
}

Memory QueryRequestTraceNode::memory_resource() const noexcept {
    return name.get_allocator().resource();
}

Vector<QueryRequestTraceNode>
QueryRequestTraceNode::from_scopes(Memory memory, std::span<const QueryRequestScope> scopes) {
    Vector<QueryRequestTraceNode> nodes(memory);
    if (scopes.size() < 2) {
        return nodes;
    }
    bool distinct = false;
    for (const auto& scope : scopes) {
        distinct |= scope.identity() != scopes.front().identity();
    }
    if (!distinct) {
        return nodes;
    }
    std::pmr::map<std::uint64_t, std::size_t> indices(memory);
    for (const auto& leaf : scopes) {
        Vector<const QueryRequestScope*> ancestry(memory);
        for (auto* current = &leaf; current; current = current->parent_request()) {
            ancestry.push_back(current);
        }
        for (auto iterator = ancestry.rbegin(); iterator != ancestry.rend(); ++iterator) {
            const auto& scope = **iterator;
            if (indices.contains(scope.identity())) {
                continue;
            }
            std::size_t parent_id;
            const auto resolve_parent = [&]() {
                if (const auto* parent = scope.parent_request()) {
                    parent_id = indices.at(parent->identity());
                    return;
                }
                parent_id = nodes.size();
                nodes.emplace_back(parent_id,
                                   std::nullopt,
                                   TraceKind::Purpose,
                                   scope.request_name(),
                                   scope.purpose());
            };
            resolve_parent();
            auto id = nodes.size();
            auto* operation = scope.operation();
            nodes.emplace_back(id,
                               parent_id,
                               TraceKind::Comment,
                               scope.request_name(),
                               scope.comment(),
                               operation ? operation->method() : std::nullopt);
            indices.emplace(scope.identity(), id);
        }
    }
    return nodes;
}

Json QueryRequestTraceNode::to_json_value(Memory memory,
                                          std::span<const QueryRequestTraceNode> nodes) {
    Json::Array values(memory);
    for (const auto& node : nodes) {
        auto value = detail::model_json(memory);
        detail::model_put(value, "id", std::uint64_t(node.id));
        const auto write_parent = [&]() {
            if (node.parent_id) {
                detail::model_put(value, "parentId", std::uint64_t(*node.parent_id));
                return;
            }
            detail::model_put(value, "parentId", Json(memory));
        };
        write_parent();
        detail::model_put(value, "kind", node.kind == TraceKind::Purpose ? "purpose" : "comment");
        detail::model_put(value, "name", node.name);
        detail::model_put(value, "detail", node.detail);
        if (node.method) {
            detail::model_put(value, "method", *node.method);
        }
        values.emplace_back(std::move(value));
    }
    return Json(memory, std::move(values));
}

void write_debug(DebugWriter& writer, QueryOperationKind value) {
    writer.raw(operation_names[operation_index(value)]);
}

void write_debug(DebugWriter& writer, const QueryOperation& value) {
    writer.structure("QueryOperation", [&](auto& fields) {
        fields.field("kind", [&](auto& out) {
            write_debug(out, value.kind());
        });
        fields.field("method", [&](auto& out) {
            if (auto method = value.method()) {
                out.tuple("Some", [&](auto& inner) {
                    inner.text(*method);
                });
                return;
            }
            out.raw("None");
        });
        fields.field("has_alias", [&](auto& out) {
            out.boolean(value.alias().has_value());
        });
    });
}

void write_debug(DebugWriter& writer, const QueryRequestScope& value) {
    writer.structure("QueryRequestScope", [&](auto& fields) {
        fields.field("name", [&](auto& out) {
            out.text(value.request_name());
        });
        fields.field("has_parent", [&](auto& out) {
            out.boolean(value.parent_request() != nullptr);
        });
    });
}

void write_debug(DebugWriter& writer, const QueryRequestTraceNode& value) {
    writer.structure("QueryRequestTraceNode", [&](auto& fields) {
        fields.field("id", [&](auto& out) {
            out.integer(value.id);
        });
        fields.field("parent_id", [&](auto& out) {
            if (value.parent_id) {
                out.tuple("Some", [&](auto& inner) {
                    inner.integer(*value.parent_id);
                });
                return;
            }
            out.raw("None");
        });
        fields.field("kind", [&](auto& out) {
            write_debug(out, value.kind);
        });
        fields.field("name", [&](auto& out) {
            out.text(value.name);
        });
        fields.field("detail", [&](auto& out) {
            out.text(value.detail);
        });
        fields.field("method", [&](auto& out) {
            if (value.method) {
                out.tuple("Some", [&](auto& inner) {
                    inner.text(*value.method);
                });
                return;
            }
            out.raw("None");
        });
    });
}
}
