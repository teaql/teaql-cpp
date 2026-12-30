# sales_order: expression

Canonical model: `sales_order`; C++ type: `SalesOrder`.

Use this action only after trusted Context/runtime and schema initialization. Choose writable fields from the [model/field index](../../ASSIST.md). The initialize/change callback accepts the typed model; implement the operation's explicit writable-field allow-list there. Do not mass-assign request JSON or accept runtime capabilities from input. Modeled roots/constants use governed startup reconciliation; these examples do not replace bootstrap.

The following is complete C++ source. It uses the generated require_value helper to report Result errors as exceptions; inspect the original Result first when typed error handling is needed.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <cstddef>
#include <string_view>
#include <utility>

namespace retail_insight_service::assist_workflows::sales_order {
inline auto readId(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getId().eval();
}
inline auto tryReadId(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getId().tryEval();
}
inline auto readRetailStoreId(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getRetailStoreId().eval();
}
inline auto tryReadRetailStoreId(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getRetailStoreId().tryEval();
}
inline auto readRetailStore(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getRetailStore().eval();
}
inline auto tryReadRetailStore(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getRetailStore().tryEval();
}
inline auto readMemberAccountId(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getMemberAccountId().eval();
}
inline auto tryReadMemberAccountId(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getMemberAccountId().tryEval();
}
inline auto readMemberAccount(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getMemberAccount().eval();
}
inline auto tryReadMemberAccount(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getMemberAccount().tryEval();
}
inline auto readSalesChannelId(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getSalesChannelId().eval();
}
inline auto tryReadSalesChannelId(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getSalesChannelId().tryEval();
}
inline auto readSalesChannel(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getSalesChannel().eval();
}
inline auto tryReadSalesChannel(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getSalesChannel().tryEval();
}
inline auto readOrderStatusId(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getOrderStatusId().eval();
}
inline auto tryReadOrderStatusId(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getOrderStatusId().tryEval();
}
inline auto readOrderStatus(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getOrderStatus().eval();
}
inline auto tryReadOrderStatus(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getOrderStatus().tryEval();
}
inline auto readOrderNumber(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getOrderNumber().eval();
}
inline auto tryReadOrderNumber(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getOrderNumber().tryEval();
}
inline auto readBusinessDate(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getBusinessDate().eval();
}
inline auto tryReadBusinessDate(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getBusinessDate().tryEval();
}
inline auto readCurrencyCode(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getCurrencyCode().eval();
}
inline auto tryReadCurrencyCode(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getCurrencyCode().tryEval();
}
inline auto readTotalMinor(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getTotalMinor().eval();
}
inline auto tryReadTotalMinor(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getTotalMinor().tryEval();
}
inline auto readCostMinor(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getCostMinor().eval();
}
inline auto tryReadCostMinor(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getCostMinor().tryEval();
}
inline auto readCreateTime(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getCreateTime().eval();
}
inline auto tryReadCreateTime(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getCreateTime().tryEval();
}
inline auto readUpdateTime(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getUpdateTime().eval();
}
inline auto tryReadUpdateTime(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getUpdateTime().tryEval();
}
inline auto readVersion(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getVersion().eval();
}
inline auto tryReadVersion(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getVersion().tryEval();
}
inline auto readSalesLineList(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getSalesLineList().eval();
}
inline auto tryReadSalesLineList(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getSalesLineList().tryEval();
}
inline auto tryReadSalesLineListSize(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getSalesLineList().size().tryEval();
}
inline auto tryReadFirstSalesLineListId(const ::retail_insight_service::SalesOrder& entity) {
    return ::retail_insight_service::E::salesOrder(entity).getSalesLineList().first().getId().tryEval();
}
inline auto tryReadSalesLineListIdAt(const ::retail_insight_service::SalesOrder& entity, std::size_t index) {
    return ::retail_insight_service::E::salesOrder(entity).getSalesLineList().get(index).getId().tryEval();
}
inline auto encodePresentation(::teaql::UserContext& user_context, const ::retail_insight_service::SalesOrder& entity) {
    return user_context.encode_entity_json(entity, ::retail_insight_service::generatedJsonFieldNamingProfile());
}
inline auto decodePresentation(::teaql::UserContext& user_context, std::string_view payload) {
    return user_context.decode_entity_json<::retail_insight_service::SalesOrder>(payload, ::retail_insight_service::generatedJsonFieldNamingProfile());
}
}
```

Returned entities, lists, references and scalar wrappers borrow their allocation Context; they do not extend its lifetime. Consume/destroy them before close or make an explicit destination copy. For update/delete, the explicit managed editable copy preserves loaded state and original version; it is not JSON hydration or graph composition. Never use a minimal or reduced scalar projection for a save target.

Keep filters identical across rows/count/facets/aggregates. Page bounds here are example application policy, not runtime limits; preserve trusted runtime materialization limits and never accept a client hard-limit override. Streams retain delivered allocations until Context close and support scalar rows without relation/aggregate enhancement. E reads issue no implicit SQL: preload every accessed field/relation, preserve loaded NULL and let NotLoaded remain a coding error. Do not retry an after-commit audit-delivery error as a rolled-back transaction.

## Current expression and JSON contracts

Expression methods: `tryEval()`, `eval()`, `unwrap()`, `isNull()`, `isNotNull()`, `orIfNull(fallback)`, `orElseIfNull(callback)` and `orDefaultIfNull()`. List expressions add `size()`, `first()` and `get(index)`. `first()` and `get(0)` retain their actual native call metadata; size is an operation. NotLoaded is never a NULL fallback.
Default NULL fallback is available only for scalar payloads with a default value. Strong Business ID payloads have no public default: use a typed `orIfNull(fallback)` or `orElseIfNull(callback)` instead. Missing-load errors never invoke a fallback.
Structured E evaluation: `tryEval()` returns a Context-bound result with `isOk()`, `isErr()`, `value()` and `error()`. Actual NULL is an empty optional success. For NotLoaded, `result.error().to_wire(user_context.memory_resource())` retains the canonical failure and attempted locations, model naming profile, native expression and preload location. No Q method names are guessed. Throwing terminals use `ExpressionLogicError`; `error.diagnostic()` exposes that same structured diagnostic. The expression contains placeholder roots and method metadata, not entity IDs or fallback values. Explicit destination copying is required before closing the source Context.
Expression composition: `map(callback)`, `andThen(node, callback)` and owning scalar `copyTo(user_context)`. Entity/list bindings are checked borrows; temporary entity entries are rejected. Scalar access is an eager snapshot. All Q/E wrappers expire with their scope; Global diagnostics must outlive surviving wrappers.

Model JSON: all four module assembly variants install the Context-owned strict codec from `generatedEntityJsonModel(user_context)`. Use `user_context.encode_entity_json(entity, generatedJsonFieldNamingProfile())` and `user_context.decode_entity_json<Model>(payload, generatedJsonFieldNamingProfile())`. These runtime methods return a Result with either the typed value or a structured entity_json::Error. Omitted fields stay NotLoaded, NULL remains explicit, and loaded empty collections remain empty. Decoded client data does not authorize Save or replace authoritative loading. No codec operation performs implicit SQL.
Batch model JSON: `generatedEntityJsonModel(user_context).deserialize_many<Model>(user_context, payload, generatedJsonFieldNamingProfile())` delegates an entity array to the shared runtime codec and returns a Result containing a Context-owned vector of typed models. Array order is retained; omitted fields, NULL and nested relations keep the same rules as single-entity decoding. A failure returns the structured error for the array operation, including its indexed location where supplied by the runtime. Decoding is not a persistence operation. Copy any retained data into its destination Context explicitly.
Wire metadata: `generatedWireFieldMappings(user_context)` returns Context-owned maps of complete predefined fields, including inherited fields, from canonical identity to the model's JSON spelling. It does not rename relations to FK storage keys. `generatedWireFieldAliases(user_context)` is the separately defined empty legacy-alias map. Copy explicitly to retain data beyond Context close.

The diagnostic to_wire(memory) result is a WireNotLoadedDiagnostic record; instance_path is its JSON Pointer string. Keep the record in its owning Context. JSON Long, ID, version and exact Decimal values use strings; Integer is a bounded i32 number and Float/Double values must be finite. Date, Time and DateTime retain their distinct semantic types. Use the same naming profile for encode and decode. Unknown fields, duplicate aliases, invalid scalars and private runtime state fail with structured value-free errors. These codecs do not authorize editing or Save.

Use the [query action](query.md) and its field links to discover the exact preload API.
