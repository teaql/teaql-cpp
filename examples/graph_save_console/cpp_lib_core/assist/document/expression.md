# document: expression

Canonical model: `document`; C++ type: `Document`.

Use this action only after trusted Context/runtime and schema initialization. Choose writable fields from the [model/field index](../../ASSIST.md). The initialize/change callback accepts the typed model; implement the operation's explicit writable-field allow-list there. Do not mass-assign request JSON or accept runtime capabilities from input. Modeled roots/constants use governed startup reconciliation; these examples do not replace bootstrap.

The following is complete C++ source. It uses the generated require_value helper to report Result errors as exceptions; inspect the original Result first when typed error handling is needed.

```cpp
#include <cpp_graph_save.hpp>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <cstddef>
#include <string_view>
#include <utility>

namespace cpp_graph_save::assist_workflows::document {
inline auto readId(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getId().eval();
}
inline auto tryReadId(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getId().tryEval();
}
inline auto readTenantId(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getTenantId().eval();
}
inline auto tryReadTenantId(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getTenantId().tryEval();
}
inline auto readTenant(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getTenant().eval();
}
inline auto tryReadTenant(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getTenant().tryEval();
}
inline auto readName(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getName().eval();
}
inline auto tryReadName(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getName().tryEval();
}
inline auto readCreatedBy(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getCreatedBy().eval();
}
inline auto tryReadCreatedBy(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getCreatedBy().tryEval();
}
inline auto readStamp(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getStamp().eval();
}
inline auto tryReadStamp(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getStamp().tryEval();
}
inline auto readVersion(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getVersion().eval();
}
inline auto tryReadVersion(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getVersion().tryEval();
}
inline auto readEntryList(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getEntryList().eval();
}
inline auto tryReadEntryList(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getEntryList().tryEval();
}
inline auto tryReadEntryListSize(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getEntryList().size().tryEval();
}
inline auto tryReadFirstEntryListId(const ::cpp_graph_save::Document& entity) {
    return ::cpp_graph_save::E::document(entity).getEntryList().first().getId().tryEval();
}
inline auto tryReadEntryListIdAt(const ::cpp_graph_save::Document& entity, std::size_t index) {
    return ::cpp_graph_save::E::document(entity).getEntryList().get(index).getId().tryEval();
}
inline auto encodePresentation(::teaql::UserContext& user_context, const ::cpp_graph_save::Document& entity) {
    return user_context.encode_entity_json(entity, ::cpp_graph_save::generatedJsonFieldNamingProfile());
}
inline auto decodePresentation(::teaql::UserContext& user_context, std::string_view payload) {
    return user_context.decode_entity_json<::cpp_graph_save::Document>(payload, ::cpp_graph_save::generatedJsonFieldNamingProfile());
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
