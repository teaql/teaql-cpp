# document: update

Canonical model: `document`; C++ type: `Document`.

Use this action only after trusted Context/runtime and schema initialization. Choose writable fields from the [model/field index](../../ASSIST.md). The initialize/change callback accepts the typed model; implement the operation's explicit writable-field allow-list there. Do not mass-assign request JSON or accept runtime capabilities from input. Modeled roots/constants use governed startup reconciliation; these examples do not replace bootstrap.

The following is complete C++ source. It uses the generated require_value helper to report Result errors as exceptions; inspect the original Result first when typed error handling is needed.

```cpp
#include <cpp_graph_save.hpp>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <utility>

namespace cpp_graph_save::assist_workflows::document {
template<class Change>
inline std::optional<std::reference_wrapper<const ::cpp_graph_save::Document>> update(
    ::teaql::UserContext& user_context, std::uint64_t id, Change&& change) {
    auto Q = user_context.queries<::cpp_graph_save::query_factory>();
    const auto& existing = ::cpp_graph_save::require_value(Q.documents().selectSelfFields().withIdIs(id)
        .comment("what: load complete scalar state for modification")
        .purpose("why: preserve authoritative state and optimistic version")
        .executeForOne(user_context).wait());
    if (!existing) {
        return std::nullopt;
    }
    auto& entity = user_context.make<::cpp_graph_save::Document>(*existing);
    std::invoke(change, entity);
    const auto& saved = ::cpp_graph_save::require_value(::cpp_graph_save::AuditedSaveExt<::cpp_graph_save::Document>::save(
        std::move(entity).audit_as("business reason: update the authorized fields"), user_context).wait());
    return std::cref(saved);
}

template<::teaql::LedgerEntity Child>
inline void includeChildForUpdate(::cpp_graph_save::Document& parent, const Child& child) {
    ::cpp_graph_save::require_value(parent.includePendingMutationsFrom(child));
}
}
```

Returned entities, lists, references and scalar wrappers borrow their allocation Context; they do not extend its lifetime. Consume/destroy them before close or make an explicit destination copy. For update/delete, the explicit managed editable copy preserves loaded state and original version; it is not JSON hydration or graph composition. Never use a minimal or reduced scalar projection for a save target.

Keep filters identical across rows/count/facets/aggregates. Page bounds here are example application policy, not runtime limits; preserve trusted runtime materialization limits and never accept a client hard-limit override. Streams retain delivered allocations until Context close and support scalar rows without relation/aggregate enhancement. E reads issue no implicit SQL: preload every accessed field/relation, preserve loaded NULL and let NotLoaded remain a coding error. Do not retry an after-commit audit-delivery error as a rolled-back transaction.

## Explicit graph composition

Create the child with its own exact Create action and set its modeled parent-reference ID using field Assist before calling the composition helper above. Load an existing parent with complete scalar state. The helper checks the Result from includePendingMutationsFrom; it copies pending intent into the parent and performs no query, Fix, Save or SQL. Save only the audited root. It retains the source child's ledger; if the child changes again, include its final intent again before saving or retrying the root.

For an additional child-local reason, consume its validated audit wrapper with `std::move(child).audit_as(reason).into_entity()` before composition. This existing runtime operation applies the reason without a separate Save or fabricated trace nodes. A child without a local reason inherits the root reason. Never join unrelated operations implicitly through Context or infer ancestry from the order of include calls.

Pending-only composition does not initialize a joined child's required Context fields or automatically run every joined child Checker. Follow the trusted participant preparation and validation boundary in the [model index](../../ASSIST.md). Cross-domain composition explicitly copies into the parent's Context; it does not rebind the source or extend either Context lifetime.
