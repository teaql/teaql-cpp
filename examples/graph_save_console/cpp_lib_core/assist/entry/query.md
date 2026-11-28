# entry: query

Canonical model: `entry`; C++ type: `Entry`.

Use this action only after trusted Context/runtime and schema initialization. Choose writable fields from the [model/field index](../../ASSIST.md). The initialize/change callback accepts the typed model; implement the operation's explicit writable-field allow-list there. Do not mass-assign request JSON or accept runtime capabilities from input. Modeled roots/constants use governed startup reconciliation; these examples do not replace bootstrap.

The following is complete C++ source. It uses the generated require_value helper to report Result errors as exceptions; inspect the original Result first when typed error handling is needed.

```cpp
#include <cpp_graph_save.hpp>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <utility>

namespace cpp_graph_save::assist_workflows::entry {
inline const ::teaql::SmartList<::cpp_graph_save::Entry>& queryById(
    ::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<::cpp_graph_save::query_factory>();
    auto request = Q.entriesMinimal().withIdIs(id).orderByIdAsc().limit(20)
        .comment("what: load the requested identity")
        .purpose("why: serve an authorized identity view");
    return ::cpp_graph_save::require_value(request.executeForList(user_context).wait());
}
}
```

Returned entities, lists, references and scalar wrappers borrow their allocation Context; they do not extend its lifetime. Consume/destroy them before close or make an explicit destination copy. For update/delete, the explicit managed editable copy preserves loaded state and original version; it is not JSON hydration or graph composition. Never use a minimal or reduced scalar projection for a save target.

Keep filters identical across rows/count/facets/aggregates. Page bounds here are example application policy, not runtime limits; preserve trusted runtime materialization limits and never accept a client hard-limit override. Streams retain delivered allocations until Context close and support scalar rows without relation/aggregate enhancement. E reads issue no implicit SQL: preload every accessed field/relation, preserve loaded NULL and let NotLoaded remain a coding error. Do not retry an after-commit audit-delivery error as a rolled-back transaction.

## Current query contracts


Common request methods: `comment(text)`, `purpose(text)`, `filter(expr)`, `andFilter(expr)`, `orFilter(expr)`, `selectSelf()`, `selectSelfFields()`, `limit(n)`, `offset(n)`, `skip(n)`, `hardLimit(n)`, `searchWithText(text)`. Purpose stages an executable type; modifiers remain available.
Embedded child requests must remain unpurposed: select relations, enhance children, facets, relation matching, grouping and aggregates with a child before its purpose() transition. The parent retains its own purpose; ordinary C++ modifiers may appear before or after that parent transition. Keep child comments and filters on the child. Root execution still requires both a nonblank comment and purpose.
Current matching: `matchingIdsOf(child)` tests IDs from the complete child selection, including its paging, ordering and options. The child must be an unpurposed request for the same model or an allowed descendant. `matchingAnyOf(child)` and its alias `matchAnyOf(child)` have different leaf semantics: they split only the child's top-level conjunction, remove direct version criteria, and AND the remaining OR alternatives with the parent's filter. Child projections, ordering and paging do not become leaf criteria. For an inheritance parent, pass a contiguous collection of its generated `<Model>MatchingRequest` values; these combine complete ID subqueries with OR. A single typed child is accepted as a one-element family alternative. Empty family alternatives and version-only leaf criteria add no filter. All inputs must share the checked Context and allocation scope; use `copyTo(user_context)` explicitly before cross-Context composition. A family wrapper does not extend Context lifetime. Unrelated models, purposed children and untyped raw queries are not matching inputs.
Dynamic fields: Q requests provide `selectDynamicFields(selection)`; models provide `dynamicFieldValues()`, `updateDynamicField(code, value)`, `deleteDynamicField(code)` and `hasPendingDynamicMutations()`. Durable fields use the runtime Context provider and audited ledger save; native getters and mutation values remain separate.
Readonly computed properties: `hasDynamicProperty(key)` reports an underscore-key projection even when its value is NULL; `dynamicProperty(key)` returns a borrowed non-NULL value, treating typed NULL and JSON null as absent. False, zero and empty text remain readable. These accessors do not allocate, execute SQL or grant durable dynamic-field write authority; returned values borrow the model's Context.
Context operations: `stream(chunk_size)`, `copyTo(user_context)`, `copyToGlobal(user_context)`, `rebindGlobal(user_context)`. Mutable request copies are independent; retained copies are explicit.
Executable methods (exactly one UserContext argument): `executeForList(user_context)`, `executeForEntityList(user_context)`, `execute(user_context)`, `executeForOne(user_context)`, `executeForStream(user_context)`, `executeForEntity(user_context)`, `executeForRows(user_context)`, `newEntity(user_context)`. Pollable results use `.wait()`; only newEntity returns a managed model directly.

Per-parent Top-N: use the field-specific select...With(child) API and configure the unpurposed child with pageOffset(offset, limit), stable field ordering and optionally topNProbeParentThreshold(threshold). Zero selects the window plan. Omitting the threshold retains the SQLite provider default, including multi-parent probe batching without SQL diagnostics. A nonzero threshold selects bounded probes only while the loaded parent count is at or below it. Each parent retains its own offset/limit; a zero child limit is a loaded empty relation. Relation/aggregate enhancement is unavailable for streams.

Facet membership counts use the full active outer filter, not its visible page. Discover the target's exact reverse-relation count through field Assist and configure it on the facet target before capture. countAs(alias) is an ordinary aggregate, not a replacement for that membership count. Read result.facet(name) and each CompactRow's get(alias); an absent alias is not zero. Selected empty nested facets retain their SmartList metadata. Keep the same business filters for rows, counts and facets.

## This model's API

## Entry
Progressive workflows: [Create](create.md), [Query](query.md), [Update](update.md), [Soft delete](delete.md), [List page](list_page.md), [Stream](stream.md), [E reads](expression.md).

Entries: `Q.entries()` and `Q.entriesMinimal()`. Evaluation: `E::entry(entity)`.

Live roll-up: `source.rollUpTo...()` creates and returns the declared parent request; `source.rollUpTo...With(parent)` returns that parent's result type. Both source and parent must be unpurposed. Pass `std::move(parent)` to transfer its live publication identity; an ordinary value copy freezes its current selection. QuerySelection, SelectQuery and requests for a different model are not roll-up inputs. Later parent modifiers remain visible to the linked source, including nested roll-ups. Execution resolves live targets when first polled, not when an unpolled operation is created. All inputs retain checked Context and allocation-domain requirements; cross-domain retention requires an explicit destination copy.
Matching and scalar relation statistics: with...Matching/without...Matching and field-statistic ...As methods accept unpurposed generated requests, QuerySelection or SelectQuery values. Matching embeds the bare query but retains complete filter metadata; its descriptor always comes from the declared relationship target. Field statistics materialize the selection before adding the aggregate, preserving the original fresh-selection options boundary. SQLite errors for unsupported statistical functions remain errors. Generated multi-step modifiers publish their complete operation metadata together after successful completion.
Relation analysis inputs: facetBy...As/AsWithOptions, groupBy...With/WithDetailsFrom, count...With, statsFrom.../As and reverse groupBy...WithDetails accept unpurposed generated requests, QuerySelection and SelectQuery values. Capture preserves complete selection metadata and snapshots without executing a child executor. Requests must share the checked Context binding; all inputs require the destination allocation domain or an explicit destination copy, including User-to-Global capture. Facet children need a nonblank comment at execution. Matching, roll-up and field-statistic methods retain separate conversion contracts.
Relation selection: `select...With(child)` accepts unpurposed requests from the same or another generated domain, or explicit QuerySelection/SelectQuery values. The runtime captures the materialized selection, including its options, without invoking a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Value inputs are kernel borrows and must remain alive through capture. Target-specific request overloads delegate to the same runtime capture and lifetime checks.
Child enhancement: `enhanceChild(child)` accepts an unpurposed request from the same or another generated domain, or explicit QuerySelection/SelectQuery values. It snapshots the complete selection and options without executing a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Ordinary wrapper captures preserve binding checks; explicit core values follow the kernel borrow contract.
Inheritance/query metadata: `matchTypes(types)` accepts Value spans and constrained input ranges, snapshots values into the bound Context and consumes single-pass ranges once. `withTypeGroup()`, `enhanceChild(request)`, `enhanceChildrenIfNeeded()` and `Q.entriesWithChildren()`. The with-children entry clears slicing, includes self fields and descendants, and does not apply the default live-version filter.

Entity helpers: `Entry::withId(user_context, id)` constructs a U64 Value in the explicit UserContext domain. `isLoaded(field)` reads scalar/relation availability; `setLoadState(state)` copies into the model's allocation domain and validates its indexed layout before replacement. An incompatible layout throws and preserves the old state; changing availability does not change field values or stage mutations.

Readonly runtime identity: `runtimeType()` reports the admitted next subtype or this model's static identity. A parent query still returns its declared C++ model; this hint does not select another repository, Checker or mutation owner. `Type` is validated before native fields and is omitted from ordinary dynamic properties and mutation values. Only the native view and its declared direct children are accepted; a deeper descendant is not a direct view. Missing/ordinary NULL retains no hint; wrong types and unknown names fail explicitly. JSON presentation retains an installed hint. Copies and shared-graph attachment preserve the loaded view; Context lifetime and explicit destination-copy requirements still apply.
General query: `withDeletedRows()`, `deletedRowsOnly()`, `appendSearchCriteria(expr)` and `filterProperty(left, FieldOperator, right)` preserve the source filter rules. `pageOffset(offset, size)`, `pageNumber(number, size)`, `pageDefault(number)`, `offsetOnly(offset)` and `top(size)` are available before/after purpose. Field `unselect...` methods preserve independent aliases; raw SQL methods follow the source explicit trusted-segment API and require application-controlled SQL.

Generic scalar criteria: the field's predicate prefix accepts `(FieldOperator, inputs)` where inputs is a range of values convertible to core Value. `create...Criteria(op, inputs)` is a const method on a bound request and returns `Ref<Expr>` in its allocation scope; append it with `appendSearchCriteria(criteria)` without another Context argument. Foreign UserContext IDs are rejected; use an explicit destination copy. Before/After and BetweenRange helpers retain source comparison and inclusive range semantics. These helpers are not generated for version, Boolean, object-reference or Business-ID fields where the original template omits them.

Scalar membership: source-supported `...In(inputs)` and `...NotIn(inputs)` accept input ranges whose elements convert to core Value, including arrays, vectors, spans and single-pass ranges. Values are copied into the bound request's allocator. Existing typed span overloads remain. The generic range overloads are omitted for Boolean, version, object-reference and Business-ID fields; Business-ID methods keep their distinct typed values. Neither route adds another Context argument.
Scalar comparisons: ordinary scalar Is/IsNot and non-ID ordered/Between methods also accept values constructible as core Value. Between can use independently typed lower/upper operands. Existing field-typed overloads remain, and the new overloads copy payloads into the bound allocator. Boolean/version/object-reference/Business-ID fields retain their separate contracts; unsupported values fail in constraints.
Text predicates: source-selected sound-like methods accept Value-constructible operands as well as text. Contains/start/end variants keep their text-only inputs. Generic sound-like overloads are omitted for large-text/password/Business-ID fields. Optional values are not implicitly converted to Value; use an explicit supported Value NULL or TypedNull when the intended criterion needs NULL. Numeric select...WithFunction helpers construct aggregate projections, and unselect removes the plain/raw field projection while preserving independent aliases and aggregates. SQLite rejects unsupported aggregate functions. SQLite rejects deferred GBK collation explicitly.
Current request state: `coreQuery()` returns an independent bare core snapshot; `query()` retains the integrated C++ representation. `queryOptions()` and `selection()` capture complete allocator-aware state. `std::move(request).intoQuery()` consumes the complete selection, applying options and child enhancements as in Rust 8.2.0. A consumed request rejects access. Destroy captured values before their Context closes, or explicitly deep-copy them into a destination scope; none of these operations extends Context lifetime or grants execution authority.
Relationship analysis: forward `groupBy...With(child)`, `groupBy...WithDetails()` and `groupBy...WithDetailsFrom(child)` use matching object queries. Forward/reverse `have...`, `haveNo...`, `with...Matching(child)` and `without...Matching(child)` preserve source membership semantics. Reverse collection `count...`, `count...As(alias)`, `count...With(alias, child)`, `statsFrom...As(alias, child)` and centrally named field aggregates attach results during executeForList/One/Page. executeForRows retains requested object grouping, relation aggregates, child enhancements and continuous aggregates through the shared row-enhancement runtime. Facets retain their separate execution contract.

Facet: `facetByDocumentAs(name, child)` defaults to all facets; `facetByDocumentAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Current aggregation: `groupBy`, `count`, `countAs`, typed field aggregates, `having`, `addAggregate` and selected-result ordering delegate to the shared runtime. SQLite implements the qualified standard-deviation, variance and bitwise kernels. Unsupported functions and deferred GBK collation fail explicitly. Read aggregate rows through `executeForRows(user_context)`; cache methods retain their source metadata and do not install an external cache integration.
Execution: `executeForCount(user_context)` returns an unsliced count; `executeForExists(user_context)` retains the query offset and limits to one compact row; `executeForFirst(user_context)` has the same first-or-empty contract as `executeForOne`. `executeForPage(user_context, offset, limit)` returns a typed list with total count. These methods require purpose and nonblank comment; only UserContext supplies runtime dependencies.

Typed JSON presentation: after `module(user_context).apply_to(user_context)`, decode with `user_context.decode_json_entity<Entry>(value)` or `user_context.decode_json_entities<Entry>(array)`. Both return Result and delegate to the shared installed-metadata runtime. Read back with `std::move(entity).into_json(user_context.memory_resource())`; nested loaded views preserve omitted fields, NULL and empty lists. Input cannot authorize a save or replace authoritative database loading. Persistent # fields and incoming runtime state are rejected.

Dynamic JSON: `filterWithJson(text)` applies model-aware self/foreign-key filters, dotted forward/reverse relation membership, `_orderBy`, `_start`, `_size`, `_pageSize` and `_page`. Read the [value and control rules](../../ASSIST.md#dynamic-json-value-and-control-rules) before composing filters: array shape and first-element type select the operator, and unknown fields add no restriction.

Result adaptation: `returnType<Model>()` changes decoding and keeps the source query identity, projections and Context. `newEntity(user_context)` still creates Entry. Result fields require appropriate projections/enhancements; adaptation does not load fields or issue SQL.

Current creation: `newEntity(user_context)` reserves a typed identity before constructing and binding the new model mutation state. Allocation failure propagates before construction. The source model retains its declared ID namespace and Context graph. Creation does not save or authorize persistence.
Fix provenance: where a model declares Context-root, Business-ID or clock fixes, Fix evidence identifies the canonical model independently of descriptor overrides. The generated Checker passes that same model identity to Business-ID allocation. Context-root assignments remain owned by trusted Context/Checker setup.

Request result markers: `returnType<T>()` accepts a non-Entity marker for request construction, inspection and composition without allocating a T. All execution methods, including compact rows/count/exists, and `newEntity(user_context)` require an Entity result. Restore an Entity marker before purpose/execution; source identity, Context binding and explicit destination-copy rules remain unchanged.

- Model: `id()` / `updateId(const std::uint64_t&)`; changed `changedId()`; evaluation `evalId()`; expression `getId()`.
- Scalar predicates: `withIdIs`, `withIdIsNot`, `withIdGreaterThan`, `withIdGreaterThanOrEqualTo`, `withIdLessThan`, `withIdLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withIdBetween(lower, upper)`, `withIdIn(std::span<const std::uint64_t>)`, `withIdNotIn(std::span<const std::uint64_t>)`, `withIdIsNull()`, `withIdIsNotNull()`.
- Projection/order/group: `selectId()`, `orderByIdAsc()`, `orderByIdDesc()`, `groupById()`.
- Group/count: `groupById()`, `groupByIdAs(alias)`, `groupByIdWithFunction(alias, function)`, `countId()` and `countIdAs(alias)`.
- Scalar aggregate: `sumId()` uses alias `"sum_id"`; `sumIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgId()` uses alias `"avg_id"`; `avgIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minId()` uses alias `"min_id"`; `minIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxId()` uses alias `"max_id"`; `maxIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [entry.id](fields/id.md).

- Model: `documentId()` / `updateDocumentId(const std::uint64_t&)`; changed `changedDocumentId()`; evaluation `evalDocumentId()`; expression `getDocumentId()`.
- Scalar predicates: `withDocumentIs`, `withDocumentIsNot`, `withDocumentGreaterThan`, `withDocumentGreaterThanOrEqualTo`, `withDocumentLessThan`, `withDocumentLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withDocumentBetween(lower, upper)`, `withDocumentIn(std::span<const std::uint64_t>)`, `withDocumentNotIn(std::span<const std::uint64_t>)`, `withDocumentIsNull()`, `withDocumentIsNotNull()`.
- Projection/order/group: `selectDocumentId()`, `orderByDocumentIdAsc()`, `orderByDocumentIdDesc()`, `groupByDocument()`.
- Group/count: `groupByDocument()`, `groupByDocumentAs(alias)`, `groupByDocumentWithFunction(alias, function)`, `countDocument()` and `countDocumentAs(alias)`.
- Forward relation: `document()` returns const Document*, `updateDocument(const Document&)`; query `selectDocument()`, `selectDocumentWith(DocumentRequest<P>)`, `withDocument(DocumentRequest<P>)`; expression `getDocument()`.
Field Assist: [entry.document](fields/document.md).

- Model: `note()` / `updateNote(std::string_view)`; changed `changedNote()`; evaluation `evalNote()`; expression `getNote()`.
- Scalar predicates: `withNoteIs`, `withNoteIsNot`, `withNoteGreaterThan`, `withNoteGreaterThanOrEqualTo`, `withNoteLessThan`, `withNoteLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withNoteBetween(lower, upper)`, `withNoteIn(std::span<const String>)`, `withNoteNotIn(std::span<const String>)`, `withNoteIsNull()`, `withNoteIsNotNull()`.
- Projection/order/group: `selectNote()`, `orderByNoteAsc()`, `orderByNoteDesc()`, `groupByNote()`.
- Group/count: `groupByNote()`, `groupByNoteAs(alias)`, `groupByNoteWithFunction(alias, function)`, `countNote()` and `countNoteAs(alias)`.
- Scalar aggregate: `sumNote()` uses alias `"sum_note"`; `sumNoteAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgNote()` uses alias `"avg_note"`; `avgNoteAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minNote()` uses alias `"min_note"`; `minNoteAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxNote()` uses alias `"max_note"`; `maxNoteAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withNoteContaining(text)`, `withNoteStartingWith(text)`, `withNoteEndingWith(text)`.
Field Assist: [entry.note](fields/note.md).

- Model: `quantity()` / `updateQuantity(const std::int64_t&)`; changed `changedQuantity()`; evaluation `evalQuantity()`; expression `getQuantity()`.
- Scalar predicates: `withQuantityIs`, `withQuantityIsNot`, `withQuantityGreaterThan`, `withQuantityGreaterThanOrEqualTo`, `withQuantityLessThan`, `withQuantityLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withQuantityBetween(lower, upper)`, `withQuantityIn(std::span<const std::int64_t>)`, `withQuantityNotIn(std::span<const std::int64_t>)`, `withQuantityIsNull()`, `withQuantityIsNotNull()`.
- Projection/order/group: `selectQuantity()`, `orderByQuantityAsc()`, `orderByQuantityDesc()`, `groupByQuantity()`.
- Group/count: `groupByQuantity()`, `groupByQuantityAs(alias)`, `groupByQuantityWithFunction(alias, function)`, `countQuantity()` and `countQuantityAs(alias)`.
- Scalar aggregate: `sumQuantity()` uses alias `"sum_quantity"`; `sumQuantityAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgQuantity()` uses alias `"avg_quantity"`; `avgQuantityAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minQuantity()` uses alias `"min_quantity"`; `minQuantityAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxQuantity()` uses alias `"max_quantity"`; `maxQuantityAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationQuantity()` and `standardDeviationQuantityAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationQuantity()` and `squareRootOfPopulationStandardDeviationQuantityAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceQuantity()` and `sampleVarianceQuantityAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceQuantity()` and `samplePopulationVarianceQuantityAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [entry.quantity](fields/quantity.md).

- Model: `createdBy()` / `updateCreatedBy(std::string_view)`; changed `changedCreatedBy()`; evaluation `evalCreatedBy()`; expression `getCreatedBy()`.
- Scalar predicates: `withCreatedByIs`, `withCreatedByIsNot`, `withCreatedByGreaterThan`, `withCreatedByGreaterThanOrEqualTo`, `withCreatedByLessThan`, `withCreatedByLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withCreatedByBetween(lower, upper)`, `withCreatedByIn(std::span<const String>)`, `withCreatedByNotIn(std::span<const String>)`, `withCreatedByIsNull()`, `withCreatedByIsNotNull()`.
- Projection/order/group: `selectCreatedBy()`, `orderByCreatedByAsc()`, `orderByCreatedByDesc()`, `groupByCreatedBy()`.
- Group/count: `groupByCreatedBy()`, `groupByCreatedByAs(alias)`, `groupByCreatedByWithFunction(alias, function)`, `countCreatedBy()` and `countCreatedByAs(alias)`.
- Scalar aggregate: `sumCreatedBy()` uses alias `"sum_created_by"`; `sumCreatedByAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreatedBy()` uses alias `"avg_created_by"`; `avgCreatedByAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreatedBy()` uses alias `"min_created_by"`; `minCreatedByAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreatedBy()` uses alias `"max_created_by"`; `maxCreatedByAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withCreatedByContaining(text)`, `withCreatedByStartingWith(text)`, `withCreatedByEndingWith(text)`.
Field Assist: [entry.created_by](fields/created_by.md).

- Model: `stamp()` / `updateStamp(std::string_view)`; changed `changedStamp()`; evaluation `evalStamp()`; expression `getStamp()`.
- Scalar predicates: `withStampIs`, `withStampIsNot`, `withStampGreaterThan`, `withStampGreaterThanOrEqualTo`, `withStampLessThan`, `withStampLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withStampBetween(lower, upper)`, `withStampIn(std::span<const String>)`, `withStampNotIn(std::span<const String>)`, `withStampIsNull()`, `withStampIsNotNull()`.
- Projection/order/group: `selectStamp()`, `orderByStampAsc()`, `orderByStampDesc()`, `groupByStamp()`.
- Group/count: `groupByStamp()`, `groupByStampAs(alias)`, `groupByStampWithFunction(alias, function)`, `countStamp()` and `countStampAs(alias)`.
- Scalar aggregate: `sumStamp()` uses alias `"sum_stamp"`; `sumStampAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgStamp()` uses alias `"avg_stamp"`; `avgStampAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minStamp()` uses alias `"min_stamp"`; `minStampAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxStamp()` uses alias `"max_stamp"`; `maxStampAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withStampContaining(text)`, `withStampStartingWith(text)`, `withStampEndingWith(text)`.
Field Assist: [entry.stamp](fields/stamp.md).

- Model: `version()` / `updateVersion(const std::int64_t&)`; changed `changedVersion()`; evaluation `evalVersion()`; expression `getVersion()`.
- Scalar predicates: `withVersionIs`, `withVersionIsNot`, `withVersionGreaterThan`, `withVersionGreaterThanOrEqualTo`, `withVersionLessThan`, `withVersionLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withVersionBetween(lower, upper)`, `withVersionIn(std::span<const std::int64_t>)`, `withVersionNotIn(std::span<const std::int64_t>)`, `withVersionIsNull()`, `withVersionIsNotNull()`.
- Projection/order/group: `selectVersion()`, `orderByVersionAsc()`, `orderByVersionDesc()`, `groupByVersion()`.
- Group/count: `groupByVersion()`, `groupByVersionAs(alias)`, `groupByVersionWithFunction(alias, function)`, `countVersion()` and `countVersionAs(alias)`.
- Scalar aggregate: `sumVersion()` uses alias `"sum_version"`; `sumVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgVersion()` uses alias `"avg_version"`; `avgVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minVersion()` uses alias `"min_version"`; `minVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxVersion()` uses alias `"max_version"`; `maxVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [entry.version](fields/version.md).

- Model relation evaluation: `evalDocument()` returns a checked entity borrow or Null/NotLoaded.
