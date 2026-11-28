# Field Assist: entry.document

Use the exact generated names below. SDK setters are not a client-writable allow-list. Do not accept internal IDs, versions, Context-root assignments or readonly/generated server fields from untrusted input. Choose writable business fields explicitly. Load complete scalar state before modifying a persisted entity. E reads preserve NULL and NotLoaded without SQL.

- Model: `documentId()` / `updateDocumentId(const std::uint64_t&)`; changed `changedDocumentId()`; evaluation `evalDocumentId()`; expression `getDocumentId()`.
- Scalar predicates: `withDocumentIs`, `withDocumentIsNot`, `withDocumentGreaterThan`, `withDocumentGreaterThanOrEqualTo`, `withDocumentLessThan`, `withDocumentLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withDocumentBetween(lower, upper)`, `withDocumentIn(std::span<const std::uint64_t>)`, `withDocumentNotIn(std::span<const std::uint64_t>)`, `withDocumentIsNull()`, `withDocumentIsNotNull()`.
- Projection/order/group: `selectDocumentId()`, `orderByDocumentIdAsc()`, `orderByDocumentIdDesc()`, `groupByDocument()`.
- Group/count: `groupByDocument()`, `groupByDocumentAs(alias)`, `groupByDocumentWithFunction(alias, function)`, `countDocument()` and `countDocumentAs(alias)`.
- Forward relation: `document()` returns const Document*, `updateDocument(const Document&)`; query `selectDocument()`, `selectDocumentWith(DocumentRequest<P>)`, `withDocument(DocumentRequest<P>)`; expression `getDocument()`.

Null alias: `withDocumentIsKnown()` selects SQL non-NULL, not E load availability.

Null alias: `withDocumentIsUnknown()` selects SQL NULL, not E load availability.

A candidate predicate occupying a Null/Known name retains its literal candidate meaning; use the exact candidate entries above.

Relation evaluation: `evalDocument()`. Matching: `withDocumentMatching(child)`, `withoutDocumentMatching(child)`. Presence: `haveDocument()`, `haveNoDocument()`. Facets: `facetByDocumentAs(name, child)`, `facetByDocumentAsWithOptions(name, child, include_all_facets)`.

Grouping/details: `groupByDocumentWith(child)`, `groupByDocumentWithDetails()`, `groupByDocumentWithDetailsFrom(child)`. Roll-up: `rollUpToDocument()`, `rollUpToDocumentWith(child)`.

[Model/action index](../../../ASSIST.md)
