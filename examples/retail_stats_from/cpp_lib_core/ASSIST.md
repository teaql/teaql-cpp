# Generated C++ model-aware API

Namespace: `retail_insight_service`. Create `auto Q = user_context.queries<query_factory>();`. Allocate with UserContext. Execute only after purpose and comment.

Runtime support: [Schema](assist/runtime/schema.md), [Customization](assist/runtime/runtime_custom.md), [Diagnostics](assist/runtime/debug.md), [Tool availability](assist/runtime/tool_api.md).

Standalone registries: `repositoryRegistry(user_context)`, `behaviorRegistry(user_context)` and `checkerRegistry(user_context)` each allocate an independent Context-owned registry using every generated model's canonical name. They do not install themselves into the Context or execute SQL. Runtime registry lookup/replacement APIs retain snake_case; generated defaults are managed objects and checked callback borrows expire with their owner. Same-domain clones share those checked callbacks; cross-domain retention requires separately allocated destination callbacks, not an implicit shared owner.
`user_context.make<LocalSchemaProvider>()` provides the separate data-service schema lookup SPI. `get_entity(canonical_name)` returns a fresh Context-owned descriptor or null for an unknown/case-mismatched name. It always uses the generated static model descriptor, independently of mutable Context metadata and the runtime schema-initialization provider. Ordinary configuration binds the SQL executor to this provider. DataServiceDialect, DataServiceMutationExecutor, DataServiceMutationError and DataServiceIdGenerator expose the corresponding SQLite provider types; DataServiceConnection remains a checked Context-bound connection reference.
Runtime configuration: `ServiceRuntimeConfig::fromEnv(user_context)` reads the model-derived `DATABASE_URL_ENV` without caching it. `databaseUrl()` exposes the retained URL. Configuration and typed error payloads use the supplied Context; destroy value wrappers before Context close or explicitly copy into the destination scope.
`serviceRuntimeFromEnv(user_context)` and `serviceRuntime(user_context, config)` prepare a SQLite URL. These entries and `serviceRuntimeFromConnection(user_context, connection)` return a Result containing a checked executor reference; check the Result before business execution. The connection entry takes a checked `DataServiceConnection` (`Ref<SqliteConnection>`), including an explicitly rebound Global connection. Expired and foreign Context references are rejected; configuration from another domain requires an explicit copy. These entries register metadata, Checker/Behavior, IDs, provider and executor but leave schema initialization explicit. `configureRuntime(user_context, filename)` retains its direct filename and manual typed-key contract; `setup` additionally ensures schema. Typed ServiceRuntimeError preserves MissingEnv, ConnectionError, Configuration, provider and runtime payloads; ordinary C++ binding/allocation exceptions retain their established behavior. URL preparation preserves source slash-pair stripping and query removal; it does not enforce SQLite URI open modes.
Constant bootstrap uses normal generation. `user_context.ensure_schema()` creates/reconciles the ordinary Domain Root and constants through the shared runtime, governed saves and configured Checker/Policy. Constants retain declaration order and object seeds use identity 1; late targets can fail foreign-key checks. Fixed zero identities retain source allocation behavior and are not idempotent. Bootstrap retries source-defined conflicts up to five attempts; configured audit delivery errors may follow a committed write. Negative identities, candidate naming collisions, invalid roots and unsupported configured scalar carriers reject before output. C++ boolean/JSON and optional Timestamp/reference bindings have independent compiler controls where the original generated Rust crate cannot compile; they are not paired runtime evidence for those broken artifacts.

Internationalization: the generated `"teaql-i18n.json"` application catalog retains canonical model vocabulary and fifteen supported locales. Read it through application-owned I/O, then call `I18nCatalog::from_json(user_context.memory_resource(), source)` and check the Result before installation. After successful parsing, `user_context.make_ref<I18nCatalog>(std::move(parsed).value())` creates the managed catalog reference; install it with `user_context.set_i18n_catalog(catalog)`. Select language with `user_context.set_locale_code(code)` before Checker execution and check its Result: UnsupportedLocale does not change the active locale. The runtime does not read the catalog file implicitly or infer a request locale from the process environment. Lookup tries application selected locale, built-in selected locale, application default locale, built-in default locale, then the stable key. Keep rule IDs unchanged and translate display messages only. Parsed value wrappers must be destroyed before Context close; installed catalogs are checked Context borrows. Global retention requires an explicit destination copy and rebind, never shared ownership.

## Dynamic JSON value and control rules

Each entity's `filterWithJson(text)` entry below uses these rules. Use canonical modeled field and relationship names, not C++ accessor spellings. Operators are inferred from JSON values; an object is not a custom operator dictionary.

| JSON field value | Inferred condition |
| --- | --- |
| The exact strings `"__is_null__"` or `"__is_not_null__"` | IS NULL or IS NOT NULL; ASCII case-insensitive, before trimming. Surrounding spaces make an ordinary contains string. |
| Any other string | Contains, after trimming the string value. |
| A number or Boolean | Equality. |
| A nonempty array whose first element is a string or object | IN, including two-element arrays. |
| Any other two-element array | BETWEEN; this is a shape rule, not a numeric-type check. |
| Other values and arrays | Equality with the converted value, or the first converted array element. An empty array fails because equality has no first value. |

First-string/first-object IN takes precedence over two-element BETWEEN: `["a", "b"]` is IN, while `[1, 2]` and `[true, false]` are BETWEEN. Other multi-element arrays do not automatically mean IN. Objects recursively convert their `id` value; a missing id converts to NULL. For example, `{"id": {"id": 7}}` converts to 7. Strings are trimmed during conversion and nested arrays remain list values. Conversion does not validate that an operand suits a modeled field or SQLite operator.

Ordering: a bare self-field string orders descending. An object uses `field` and Boolean `useAsc` (default false); an array processes only object entries. Unknown fields and dotted ordering paths are ignored. Orders append to existing orders.

Paging: nonnegative integer `_start` sets the offset and `_size` sets the limit; `_pageSize` overrides `_size`. A positive `_page` then sets offset to (page - 1) times the explicit page size, existing limit or default 10, in that order; arithmetic saturates. Page zero and wrong control types are ignored. Controls run in this fixed order regardless of JSON key order.

Composition: filters and orders accumulate across calls; a non-object input is a no-op. Keys starting with an underscore are reserved; other unknown fields add no restriction. A recognized dotted relation retains its live-row child filter even if the leaf is unknown. Malformed JSON throws a Context-borrowed diagnostic. Query input does not install trusted metadata, supply request intent or authorize writes; validate the application's allowed filter surface.

## RetailGroup
Progressive workflows: [Write](assist/retail_group/write.md), [Query](assist/retail_group/query.md), [List page](assist/retail_group/list_page.md), [Stream](assist/retail_group/stream.md), [E reads](assist/retail_group/expression.md).

Entries: `Q.retailGroups()` and `Q.retailGroupsMinimal()`. Evaluation: `E::retailGroup(entity)`.

Live roll-up: `source.rollUpTo...()` creates and returns the declared parent request; `source.rollUpTo...With(parent)` returns that parent's result type. Both source and parent must be unpurposed. Pass `std::move(parent)` to transfer its live publication identity; an ordinary value copy freezes its current selection. QuerySelection, SelectQuery and requests for a different model are not roll-up inputs. Later parent modifiers remain visible to the linked source, including nested roll-ups. Execution resolves live targets when first polled, not when an unpolled operation is created. All inputs retain checked Context and allocation-domain requirements; cross-domain retention requires an explicit destination copy.
Matching and scalar relation statistics: with...Matching/without...Matching and field-statistic ...As methods accept unpurposed generated requests, QuerySelection or SelectQuery values. Matching embeds the bare query but retains complete filter metadata; its descriptor always comes from the declared relationship target. Field statistics materialize the selection before adding the aggregate, preserving the original fresh-selection options boundary. SQLite errors for unsupported statistical functions remain errors. Generated multi-step modifiers publish their complete operation metadata together after successful completion.
Relation analysis inputs: facetBy...As/AsWithOptions, groupBy...With/WithDetailsFrom, count...With, statsFrom.../As and reverse groupBy...WithDetails accept unpurposed generated requests, QuerySelection and SelectQuery values. Capture preserves complete selection metadata and snapshots without executing a child executor. Requests must share the checked Context binding; all inputs require the destination allocation domain or an explicit destination copy, including User-to-Global capture. Facet children need a nonblank comment at execution. Matching, roll-up and field-statistic methods retain separate conversion contracts.
Relation selection: `select...With(child)` accepts unpurposed requests from the same or another generated domain, or explicit QuerySelection/SelectQuery values. The runtime captures the materialized selection, including its options, without invoking a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Value inputs are kernel borrows and must remain alive through capture. Target-specific request overloads delegate to the same runtime capture and lifetime checks.
Child enhancement: `enhanceChild(child)` accepts an unpurposed request from the same or another generated domain, or explicit QuerySelection/SelectQuery values. It snapshots the complete selection and options without executing a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Ordinary wrapper captures preserve binding checks; explicit core values follow the kernel borrow contract.
Inheritance/query metadata: `matchTypes(types)` accepts Value spans and constrained input ranges, snapshots values into the bound Context and consumes single-pass ranges once. `withTypeGroup()`, `enhanceChild(request)`, `enhanceChildrenIfNeeded()` and `Q.retailGroupsWithChildren()`. The with-children entry clears slicing, includes self fields and descendants, and does not apply the default live-version filter.

Entity helpers: `RetailGroup::withId(user_context, id)` constructs a U64 Value in the explicit UserContext domain. `isLoaded(field)` reads scalar/relation availability; `setLoadState(state)` copies into the model's allocation domain and validates its indexed layout before replacement. An incompatible layout throws and preserves the old state; changing availability does not change field values or stage mutations.

Readonly runtime identity: `runtimeType()` reports the admitted next subtype or this model's static identity. A parent query still returns its declared C++ model; this hint does not select another repository, Checker or mutation owner. `Type` is validated before native fields and is omitted from ordinary dynamic properties and mutation values. Only the native view and its declared direct children are accepted; a deeper descendant is not a direct view. Missing/ordinary NULL retains no hint; wrong types and unknown names fail explicitly. JSON presentation retains an installed hint. Copies and shared-graph attachment preserve the loaded view; Context lifetime and explicit destination-copy requirements still apply.
General query: `withDeletedRows()`, `deletedRowsOnly()`, `appendSearchCriteria(expr)` and `filterProperty(left, FieldOperator, right)` preserve the source filter rules. `pageOffset(offset, size)`, `pageNumber(number, size)`, `pageDefault(number)`, `offsetOnly(offset)` and `top(size)` are available before/after purpose. Field `unselect...` methods preserve independent aliases; raw SQL methods follow the source explicit trusted-segment API and require application-controlled SQL.

Generic scalar criteria: the field's predicate prefix accepts `(FieldOperator, inputs)` where inputs is a range of values convertible to core Value. `create...Criteria(op, inputs)` is a const method on a bound request and returns `Ref<Expr>` in its allocation scope; append it with `appendSearchCriteria(criteria)` without another Context argument. Foreign UserContext IDs are rejected; use an explicit destination copy. Before/After and BetweenRange helpers retain source comparison and inclusive range semantics. These helpers are not generated for version, Boolean, object-reference or Business-ID fields where the original template omits them.

Scalar membership: source-supported `...In(inputs)` and `...NotIn(inputs)` accept input ranges whose elements convert to core Value, including arrays, vectors, spans and single-pass ranges. Values are copied into the bound request's allocator. Existing typed span overloads remain. The generic range overloads are omitted for Boolean, version, object-reference and Business-ID fields; Business-ID methods keep their distinct typed values. Neither route adds another Context argument.
Scalar comparisons: ordinary scalar Is/IsNot and non-ID ordered/Between methods also accept values constructible as core Value. Between can use independently typed lower/upper operands. Existing field-typed overloads remain, and the new overloads copy payloads into the bound allocator. Boolean/version/object-reference/Business-ID fields retain their separate contracts; unsupported values fail in constraints.
Text predicates: source-selected sound-like methods accept Value-constructible operands as well as text. Contains/start/end variants keep their text-only inputs. Generic sound-like overloads are omitted for large-text/password/Business-ID fields. Optional values are not implicitly converted to Value; use an explicit supported Value NULL or TypedNull when the intended criterion needs NULL. Numeric select...WithFunction helpers construct aggregate projections, and unselect removes the plain/raw field projection while preserving independent aliases and aggregates. SQLite rejects unsupported aggregate functions. SQLite rejects deferred GBK collation explicitly.
Current request state: `coreQuery()` returns an independent bare core snapshot; `query()` retains the integrated C++ representation. `queryOptions()` and `selection()` capture complete allocator-aware state. `std::move(request).intoQuery()` consumes the complete selection, applying options and child enhancements as in Rust 8.2.0. A consumed request rejects access. Destroy captured values before their Context closes, or explicitly deep-copy them into a destination scope; none of these operations extends Context lifetime or grants execution authority.
Relationship analysis: forward `groupBy...With(child)`, `groupBy...WithDetails()` and `groupBy...WithDetailsFrom(child)` use matching object queries. Forward/reverse `have...`, `haveNo...`, `with...Matching(child)` and `without...Matching(child)` preserve source membership semantics. Reverse collection `count...`, `count...As(alias)`, `count...With(alias, child)`, `statsFrom...As(alias, child)` and centrally named field aggregates attach results during executeForList/One/Page. executeForRows retains requested object grouping, relation aggregates, child enhancements and continuous aggregates through the shared row-enhancement runtime. Facets retain their separate execution contract.

Current aggregation: `groupBy`, `count`, `countAs`, typed field aggregates, `having`, `addAggregate` and selected-result ordering delegate to the shared runtime. SQLite implements the qualified standard-deviation, variance and bitwise kernels. Unsupported functions and deferred GBK collation fail explicitly. Read aggregate rows through `executeForRows(user_context)`; cache methods retain their source metadata and do not install an external cache integration.
Execution: `executeForCount(user_context)` returns an unsliced count; `executeForExists(user_context)` retains the query offset and limits to one compact row; `executeForFirst(user_context)` has the same first-or-empty contract as `executeForOne`. `executeForPage(user_context, offset, limit)` returns a typed list with total count. These methods require purpose and nonblank comment; only UserContext supplies runtime dependencies.

Typed JSON presentation: after `module(user_context).apply_to(user_context)`, decode with `user_context.decode_json_entity<RetailGroup>(value)` or `user_context.decode_json_entities<RetailGroup>(array)`. Both return Result and delegate to the shared installed-metadata runtime. Read back with `std::move(entity).into_json(user_context.memory_resource())`; nested loaded views preserve omitted fields, NULL and empty lists. Input cannot authorize a save or replace authoritative database loading. Persistent # fields and incoming runtime state are rejected.

Dynamic JSON: `filterWithJson(text)` applies model-aware self/foreign-key filters, dotted forward/reverse relation membership, `_orderBy`, `_start`, `_size`, `_pageSize` and `_page`. Read the [value and control rules](#dynamic-json-value-and-control-rules) before composing filters: array shape and first-element type select the operator, and unknown fields add no restriction.

Result adaptation: `returnType<Model>()` changes decoding and keeps the source query identity, projections and Context. `newEntity(user_context)` still creates RetailGroup. Result fields require appropriate projections/enhancements; adaptation does not load fields or issue SQL.

Current creation: `newEntity(user_context)` reserves a typed identity before constructing and binding the new model mutation state. Allocation failure propagates before construction. The source model retains its declared ID namespace and Context graph. Creation does not save or authorize persistence.
Fix provenance: where a model declares Context-root, Business-ID or clock fixes, Fix evidence identifies the canonical model independently of descriptor overrides. The generated Checker passes that same model identity to Business-ID allocation. Context-root assignments remain owned by trusted Context/Checker setup.

Request result markers: `returnType<T>()` accepts a non-Entity marker for request construction, inspection and composition without allocating a T. All execution methods, including compact rows/count/exists, and `newEntity(user_context)` require an Entity result. Restore an Entity marker before purpose/execution; source identity, Context binding and explicit destination-copy rules remain unchanged.

- Model: `id()`; Managed by the generated runtime. Changed `changedId()`; evaluation `evalId()`; expression `getId()`.
- Scalar predicates: `withIdIs`, `withIdIsNot`, `withIdGreaterThan`, `withIdGreaterThanOrEqualTo`, `withIdLessThan`, `withIdLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withIdBetween(lower, upper)`, `withIdIn(std::span<const std::uint64_t>)`, `withIdNotIn(std::span<const std::uint64_t>)`, `withIdIsNull()`, `withIdIsNotNull()`.
- Projection/order/group: `selectId()`, `orderByIdAsc()`, `orderByIdDesc()`, `groupById()`.
- Group/count: `groupById()`, `groupByIdAs(alias)`, `groupByIdWithFunction(alias, function)`, `countId()` and `countIdAs(alias)`.
- Scalar aggregate: `sumId()` uses alias `"sum_id"`; `sumIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgId()` uses alias `"avg_id"`; `avgIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minId()` uses alias `"min_id"`; `minIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxId()` uses alias `"max_id"`; `maxIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [retail_group.id](assist/retail_group/fields/id.md).

- Model: `name()` / `updateName(std::string_view)`; changed `changedName()`; evaluation `evalName()`; expression `getName()`.
- Candidate filters: `withNameIsSummitRetail()` and `withNameIsNotSummitRetail()`; exact value `Summit Retail`.
- Scalar predicates: `withNameIs`, `withNameIsNot`, `withNameGreaterThan`, `withNameGreaterThanOrEqualTo`, `withNameLessThan`, `withNameLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withNameBetween(lower, upper)`, `withNameIn(std::span<const String>)`, `withNameNotIn(std::span<const String>)`, `withNameIsNull()`, `withNameIsNotNull()`.
- Projection/order/group: `selectName()`, `orderByNameAsc()`, `orderByNameDesc()`, `groupByName()`.
- Group/count: `groupByName()`, `groupByNameAs(alias)`, `groupByNameWithFunction(alias, function)`, `countName()` and `countNameAs(alias)`.
- Scalar aggregate: `sumName()` uses alias `"sum_name"`; `sumNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgName()` uses alias `"avg_name"`; `avgNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minName()` uses alias `"min_name"`; `minNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxName()` uses alias `"max_name"`; `maxNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withNameContaining(text)`, `withNameStartingWith(text)`, `withNameEndingWith(text)`.
Field Assist: [retail_group.name](assist/retail_group/fields/name.md).

- Model: `createTime()`; Managed by the generated runtime. Changed `changedCreateTime()`; evaluation `evalCreateTime()`; expression `getCreateTime()`.
- Candidate filters: `withCreateTimeIsCreateTime()` and `withCreateTimeIsNotCreateTime()`; exact value `createTime()`.
- Scalar predicates: `withCreateTimeIs`, `withCreateTimeIsNot`, `withCreateTimeGreaterThan`, `withCreateTimeGreaterThanOrEqualTo`, `withCreateTimeLessThan`, `withCreateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withCreateTimeBetween(lower, upper)`, `withCreateTimeIn(std::span<const Timestamp>)`, `withCreateTimeNotIn(std::span<const Timestamp>)`, `withCreateTimeIsNull()`, `withCreateTimeIsNotNull()`.
- Projection/order/group: `selectCreateTime()`, `orderByCreateTimeAsc()`, `orderByCreateTimeDesc()`, `groupByCreateTime()`.
- Group/count: `groupByCreateTime()`, `groupByCreateTimeAs(alias)`, `groupByCreateTimeWithFunction(alias, function)`, `countCreateTime()` and `countCreateTimeAs(alias)`.
- Scalar aggregate: `sumCreateTime()` uses alias `"sum_create_time"`; `sumCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreateTime()` uses alias `"avg_create_time"`; `avgCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreateTime()` uses alias `"min_create_time"`; `minCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreateTime()` uses alias `"max_create_time"`; `maxCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [retail_group.create_time](assist/retail_group/fields/create_time.md).

- Model: `updateTime()`; Managed by the generated runtime. Changed `changedUpdateTime()`; evaluation `evalUpdateTime()`; expression `getUpdateTime()`.
- Candidate filters: `withUpdateTimeIsUpdateTime()` and `withUpdateTimeIsNotUpdateTime()`; exact value `updateTime()`.
- Scalar predicates: `withUpdateTimeIs`, `withUpdateTimeIsNot`, `withUpdateTimeGreaterThan`, `withUpdateTimeGreaterThanOrEqualTo`, `withUpdateTimeLessThan`, `withUpdateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withUpdateTimeBetween(lower, upper)`, `withUpdateTimeIn(std::span<const Timestamp>)`, `withUpdateTimeNotIn(std::span<const Timestamp>)`, `withUpdateTimeIsNull()`, `withUpdateTimeIsNotNull()`.
- Projection/order/group: `selectUpdateTime()`, `orderByUpdateTimeAsc()`, `orderByUpdateTimeDesc()`, `groupByUpdateTime()`.
- Group/count: `groupByUpdateTime()`, `groupByUpdateTimeAs(alias)`, `groupByUpdateTimeWithFunction(alias, function)`, `countUpdateTime()` and `countUpdateTimeAs(alias)`.
- Scalar aggregate: `sumUpdateTime()` uses alias `"sum_update_time"`; `sumUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUpdateTime()` uses alias `"avg_update_time"`; `avgUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUpdateTime()` uses alias `"min_update_time"`; `minUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUpdateTime()` uses alias `"max_update_time"`; `maxUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [retail_group.update_time](assist/retail_group/fields/update_time.md).

- Model: `version()`; Managed by the generated runtime. Changed `changedVersion()`; evaluation `evalVersion()`; expression `getVersion()`.
- Scalar predicates: `withVersionIs`, `withVersionIsNot`, `withVersionGreaterThan`, `withVersionGreaterThanOrEqualTo`, `withVersionLessThan`, `withVersionLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withVersionBetween(lower, upper)`, `withVersionIn(std::span<const std::int64_t>)`, `withVersionNotIn(std::span<const std::int64_t>)`, `withVersionIsNull()`, `withVersionIsNotNull()`.
- Projection/order/group: `selectVersion()`, `orderByVersionAsc()`, `orderByVersionDesc()`, `groupByVersion()`.
- Group/count: `groupByVersion()`, `groupByVersionAs(alias)`, `groupByVersionWithFunction(alias, function)`, `countVersion()` and `countVersionAs(alias)`.
- Scalar aggregate: `sumVersion()` uses alias `"sum_version"`; `sumVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgVersion()` uses alias `"avg_version"`; `avgVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minVersion()` uses alias `"min_version"`; `minVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxVersion()` uses alias `"max_version"`; `maxVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [retail_group.version](assist/retail_group/fields/version.md).

- Model relation evaluation: `evalSalesRegionList()`; query view handle: `salesRegionListHandle()`.
- Reverse relation: `salesRegionList()` returns SmartList<SalesRegion>&; query `selectSalesRegionList()`, `selectSalesRegionListWith(SalesRegionRequest<P>)`, `withSalesRegionList(SalesRegionRequest<P>)`; expression `getSalesRegionList()`.
Field Assist: [retail_group.sales_region_list](assist/retail_group/fields/sales_region_list.md).

- Model relation evaluation: `evalMemberAccountList()`; query view handle: `memberAccountListHandle()`.
- Reverse relation: `memberAccountList()` returns SmartList<MemberAccount>&; query `selectMemberAccountList()`, `selectMemberAccountListWith(MemberAccountRequest<P>)`, `withMemberAccountList(MemberAccountRequest<P>)`; expression `getMemberAccountList()`.
Field Assist: [retail_group.member_account_list](assist/retail_group/fields/member_account_list.md).

- Model relation evaluation: `evalProductCategoryList()`; query view handle: `productCategoryListHandle()`.
- Reverse relation: `productCategoryList()` returns SmartList<ProductCategory>&; query `selectProductCategoryList()`, `selectProductCategoryListWith(ProductCategoryRequest<P>)`, `withProductCategoryList(ProductCategoryRequest<P>)`; expression `getProductCategoryList()`.
Field Assist: [retail_group.product_category_list](assist/retail_group/fields/product_category_list.md).

- Model relation evaluation: `evalSalesChannelList()`; query view handle: `salesChannelListHandle()`.
- Reverse relation: `salesChannelList()` returns SmartList<SalesChannel>&; query `selectSalesChannelList()`, `selectSalesChannelListWith(SalesChannelRequest<P>)`, `withSalesChannelList(SalesChannelRequest<P>)`; expression `getSalesChannelList()`.
Field Assist: [retail_group.sales_channel_list](assist/retail_group/fields/sales_channel_list.md).

- Model relation evaluation: `evalOrderStatusList()`; query view handle: `orderStatusListHandle()`.
- Reverse relation: `orderStatusList()` returns SmartList<OrderStatus>&; query `selectOrderStatusList()`, `selectOrderStatusListWith(OrderStatusRequest<P>)`, `withOrderStatusList(OrderStatusRequest<P>)`; expression `getOrderStatusList()`.
Field Assist: [retail_group.order_status_list](assist/retail_group/fields/order_status_list.md).

- Model relation evaluation: `evalRefundStatusList()`; query view handle: `refundStatusListHandle()`.
- Reverse relation: `refundStatusList()` returns SmartList<RefundStatus>&; query `selectRefundStatusList()`, `selectRefundStatusListWith(RefundStatusRequest<P>)`, `withRefundStatusList(RefundStatusRequest<P>)`; expression `getRefundStatusList()`.
Field Assist: [retail_group.refund_status_list](assist/retail_group/fields/refund_status_list.md).

## SalesRegion
Progressive workflows: [Write](assist/sales_region/write.md), [Query](assist/sales_region/query.md), [List page](assist/sales_region/list_page.md), [Stream](assist/sales_region/stream.md), [E reads](assist/sales_region/expression.md).

Entries: `Q.salesRegions()` and `Q.salesRegionsMinimal()`. Evaluation: `E::salesRegion(entity)`.

Live roll-up: `source.rollUpTo...()` creates and returns the declared parent request; `source.rollUpTo...With(parent)` returns that parent's result type. Both source and parent must be unpurposed. Pass `std::move(parent)` to transfer its live publication identity; an ordinary value copy freezes its current selection. QuerySelection, SelectQuery and requests for a different model are not roll-up inputs. Later parent modifiers remain visible to the linked source, including nested roll-ups. Execution resolves live targets when first polled, not when an unpolled operation is created. All inputs retain checked Context and allocation-domain requirements; cross-domain retention requires an explicit destination copy.
Matching and scalar relation statistics: with...Matching/without...Matching and field-statistic ...As methods accept unpurposed generated requests, QuerySelection or SelectQuery values. Matching embeds the bare query but retains complete filter metadata; its descriptor always comes from the declared relationship target. Field statistics materialize the selection before adding the aggregate, preserving the original fresh-selection options boundary. SQLite errors for unsupported statistical functions remain errors. Generated multi-step modifiers publish their complete operation metadata together after successful completion.
Relation analysis inputs: facetBy...As/AsWithOptions, groupBy...With/WithDetailsFrom, count...With, statsFrom.../As and reverse groupBy...WithDetails accept unpurposed generated requests, QuerySelection and SelectQuery values. Capture preserves complete selection metadata and snapshots without executing a child executor. Requests must share the checked Context binding; all inputs require the destination allocation domain or an explicit destination copy, including User-to-Global capture. Facet children need a nonblank comment at execution. Matching, roll-up and field-statistic methods retain separate conversion contracts.
Relation selection: `select...With(child)` accepts unpurposed requests from the same or another generated domain, or explicit QuerySelection/SelectQuery values. The runtime captures the materialized selection, including its options, without invoking a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Value inputs are kernel borrows and must remain alive through capture. Target-specific request overloads delegate to the same runtime capture and lifetime checks.
Child enhancement: `enhanceChild(child)` accepts an unpurposed request from the same or another generated domain, or explicit QuerySelection/SelectQuery values. It snapshots the complete selection and options without executing a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Ordinary wrapper captures preserve binding checks; explicit core values follow the kernel borrow contract.
Inheritance/query metadata: `matchTypes(types)` accepts Value spans and constrained input ranges, snapshots values into the bound Context and consumes single-pass ranges once. `withTypeGroup()`, `enhanceChild(request)`, `enhanceChildrenIfNeeded()` and `Q.salesRegionsWithChildren()`. The with-children entry clears slicing, includes self fields and descendants, and does not apply the default live-version filter.

Entity helpers: `SalesRegion::withId(user_context, id)` constructs a U64 Value in the explicit UserContext domain. `isLoaded(field)` reads scalar/relation availability; `setLoadState(state)` copies into the model's allocation domain and validates its indexed layout before replacement. An incompatible layout throws and preserves the old state; changing availability does not change field values or stage mutations.

Readonly runtime identity: `runtimeType()` reports the admitted next subtype or this model's static identity. A parent query still returns its declared C++ model; this hint does not select another repository, Checker or mutation owner. `Type` is validated before native fields and is omitted from ordinary dynamic properties and mutation values. Only the native view and its declared direct children are accepted; a deeper descendant is not a direct view. Missing/ordinary NULL retains no hint; wrong types and unknown names fail explicitly. JSON presentation retains an installed hint. Copies and shared-graph attachment preserve the loaded view; Context lifetime and explicit destination-copy requirements still apply.
General query: `withDeletedRows()`, `deletedRowsOnly()`, `appendSearchCriteria(expr)` and `filterProperty(left, FieldOperator, right)` preserve the source filter rules. `pageOffset(offset, size)`, `pageNumber(number, size)`, `pageDefault(number)`, `offsetOnly(offset)` and `top(size)` are available before/after purpose. Field `unselect...` methods preserve independent aliases; raw SQL methods follow the source explicit trusted-segment API and require application-controlled SQL.

Generic scalar criteria: the field's predicate prefix accepts `(FieldOperator, inputs)` where inputs is a range of values convertible to core Value. `create...Criteria(op, inputs)` is a const method on a bound request and returns `Ref<Expr>` in its allocation scope; append it with `appendSearchCriteria(criteria)` without another Context argument. Foreign UserContext IDs are rejected; use an explicit destination copy. Before/After and BetweenRange helpers retain source comparison and inclusive range semantics. These helpers are not generated for version, Boolean, object-reference or Business-ID fields where the original template omits them.

Scalar membership: source-supported `...In(inputs)` and `...NotIn(inputs)` accept input ranges whose elements convert to core Value, including arrays, vectors, spans and single-pass ranges. Values are copied into the bound request's allocator. Existing typed span overloads remain. The generic range overloads are omitted for Boolean, version, object-reference and Business-ID fields; Business-ID methods keep their distinct typed values. Neither route adds another Context argument.
Scalar comparisons: ordinary scalar Is/IsNot and non-ID ordered/Between methods also accept values constructible as core Value. Between can use independently typed lower/upper operands. Existing field-typed overloads remain, and the new overloads copy payloads into the bound allocator. Boolean/version/object-reference/Business-ID fields retain their separate contracts; unsupported values fail in constraints.
Text predicates: source-selected sound-like methods accept Value-constructible operands as well as text. Contains/start/end variants keep their text-only inputs. Generic sound-like overloads are omitted for large-text/password/Business-ID fields. Optional values are not implicitly converted to Value; use an explicit supported Value NULL or TypedNull when the intended criterion needs NULL. Numeric select...WithFunction helpers construct aggregate projections, and unselect removes the plain/raw field projection while preserving independent aliases and aggregates. SQLite rejects unsupported aggregate functions. SQLite rejects deferred GBK collation explicitly.
Current request state: `coreQuery()` returns an independent bare core snapshot; `query()` retains the integrated C++ representation. `queryOptions()` and `selection()` capture complete allocator-aware state. `std::move(request).intoQuery()` consumes the complete selection, applying options and child enhancements as in Rust 8.2.0. A consumed request rejects access. Destroy captured values before their Context closes, or explicitly deep-copy them into a destination scope; none of these operations extends Context lifetime or grants execution authority.
Relationship analysis: forward `groupBy...With(child)`, `groupBy...WithDetails()` and `groupBy...WithDetailsFrom(child)` use matching object queries. Forward/reverse `have...`, `haveNo...`, `with...Matching(child)` and `without...Matching(child)` preserve source membership semantics. Reverse collection `count...`, `count...As(alias)`, `count...With(alias, child)`, `statsFrom...As(alias, child)` and centrally named field aggregates attach results during executeForList/One/Page. executeForRows retains requested object grouping, relation aggregates, child enhancements and continuous aggregates through the shared row-enhancement runtime. Facets retain their separate execution contract.

Facet: `facetByRetailGroupAs(name, child)` defaults to all facets; `facetByRetailGroupAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Current aggregation: `groupBy`, `count`, `countAs`, typed field aggregates, `having`, `addAggregate` and selected-result ordering delegate to the shared runtime. SQLite implements the qualified standard-deviation, variance and bitwise kernels. Unsupported functions and deferred GBK collation fail explicitly. Read aggregate rows through `executeForRows(user_context)`; cache methods retain their source metadata and do not install an external cache integration.
Execution: `executeForCount(user_context)` returns an unsliced count; `executeForExists(user_context)` retains the query offset and limits to one compact row; `executeForFirst(user_context)` has the same first-or-empty contract as `executeForOne`. `executeForPage(user_context, offset, limit)` returns a typed list with total count. These methods require purpose and nonblank comment; only UserContext supplies runtime dependencies.

Typed JSON presentation: after `module(user_context).apply_to(user_context)`, decode with `user_context.decode_json_entity<SalesRegion>(value)` or `user_context.decode_json_entities<SalesRegion>(array)`. Both return Result and delegate to the shared installed-metadata runtime. Read back with `std::move(entity).into_json(user_context.memory_resource())`; nested loaded views preserve omitted fields, NULL and empty lists. Input cannot authorize a save or replace authoritative database loading. Persistent # fields and incoming runtime state are rejected.

Dynamic JSON: `filterWithJson(text)` applies model-aware self/foreign-key filters, dotted forward/reverse relation membership, `_orderBy`, `_start`, `_size`, `_pageSize` and `_page`. Read the [value and control rules](#dynamic-json-value-and-control-rules) before composing filters: array shape and first-element type select the operator, and unknown fields add no restriction.

Result adaptation: `returnType<Model>()` changes decoding and keeps the source query identity, projections and Context. `newEntity(user_context)` still creates SalesRegion. Result fields require appropriate projections/enhancements; adaptation does not load fields or issue SQL.

Current creation: `newEntity(user_context)` reserves a typed identity before constructing and binding the new model mutation state. Allocation failure propagates before construction. The source model retains its declared ID namespace and Context graph. Creation does not save or authorize persistence.
Fix provenance: where a model declares Context-root, Business-ID or clock fixes, Fix evidence identifies the canonical model independently of descriptor overrides. The generated Checker passes that same model identity to Business-ID allocation. Context-root assignments remain owned by trusted Context/Checker setup.

Request result markers: `returnType<T>()` accepts a non-Entity marker for request construction, inspection and composition without allocating a T. All execution methods, including compact rows/count/exists, and `newEntity(user_context)` require an Entity result. Restore an Entity marker before purpose/execution; source identity, Context binding and explicit destination-copy rules remain unchanged.

- Model: `id()`; Managed by the generated runtime. Changed `changedId()`; evaluation `evalId()`; expression `getId()`.
- Scalar predicates: `withIdIs`, `withIdIsNot`, `withIdGreaterThan`, `withIdGreaterThanOrEqualTo`, `withIdLessThan`, `withIdLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withIdBetween(lower, upper)`, `withIdIn(std::span<const std::uint64_t>)`, `withIdNotIn(std::span<const std::uint64_t>)`, `withIdIsNull()`, `withIdIsNotNull()`.
- Projection/order/group: `selectId()`, `orderByIdAsc()`, `orderByIdDesc()`, `groupById()`.
- Group/count: `groupById()`, `groupByIdAs(alias)`, `groupByIdWithFunction(alias, function)`, `countId()` and `countIdAs(alias)`.
- Scalar aggregate: `sumId()` uses alias `"sum_id"`; `sumIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgId()` uses alias `"avg_id"`; `avgIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minId()` uses alias `"min_id"`; `minIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxId()` uses alias `"max_id"`; `maxIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_region.id](assist/sales_region/fields/id.md).

- Model: `retailGroupId()` / `updateRetailGroupId(const std::uint64_t&)`; changed `changedRetailGroupId()`; evaluation `evalRetailGroupId()`; expression `getRetailGroupId()`.
- Scalar predicates: `withRetailGroupIs`, `withRetailGroupIsNot`, `withRetailGroupGreaterThan`, `withRetailGroupGreaterThanOrEqualTo`, `withRetailGroupLessThan`, `withRetailGroupLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withRetailGroupBetween(lower, upper)`, `withRetailGroupIn(std::span<const std::uint64_t>)`, `withRetailGroupNotIn(std::span<const std::uint64_t>)`, `withRetailGroupIsNull()`, `withRetailGroupIsNotNull()`.
- Projection/order/group: `selectRetailGroupId()`, `orderByRetailGroupIdAsc()`, `orderByRetailGroupIdDesc()`, `groupByRetailGroup()`.
- Group/count: `groupByRetailGroup()`, `groupByRetailGroupAs(alias)`, `groupByRetailGroupWithFunction(alias, function)`, `countRetailGroup()` and `countRetailGroupAs(alias)`.
- Forward relation: `retailGroup()` returns const RetailGroup*, `updateRetailGroup(const RetailGroup&)`; query `selectRetailGroup()`, `selectRetailGroupWith(RetailGroupRequest<P>)`, `withRetailGroup(RetailGroupRequest<P>)`; expression `getRetailGroup()`.
Field Assist: [sales_region.retail_group](assist/sales_region/fields/retail_group.md).

- Model: `regionCode()` / `updateRegionCode(std::string_view)`; changed `changedRegionCode()`; evaluation `evalRegionCode()`; expression `getRegionCode()`.
- Scalar predicates: `withRegionCodeIs`, `withRegionCodeIsNot`, `withRegionCodeGreaterThan`, `withRegionCodeGreaterThanOrEqualTo`, `withRegionCodeLessThan`, `withRegionCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withRegionCodeBetween(lower, upper)`, `withRegionCodeIn(std::span<const String>)`, `withRegionCodeNotIn(std::span<const String>)`, `withRegionCodeIsNull()`, `withRegionCodeIsNotNull()`.
- Projection/order/group: `selectRegionCode()`, `orderByRegionCodeAsc()`, `orderByRegionCodeDesc()`, `groupByRegionCode()`.
- Group/count: `groupByRegionCode()`, `groupByRegionCodeAs(alias)`, `groupByRegionCodeWithFunction(alias, function)`, `countRegionCode()` and `countRegionCodeAs(alias)`.
- Scalar aggregate: `sumRegionCode()` uses alias `"sum_region_code"`; `sumRegionCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgRegionCode()` uses alias `"avg_region_code"`; `avgRegionCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minRegionCode()` uses alias `"min_region_code"`; `minRegionCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxRegionCode()` uses alias `"max_region_code"`; `maxRegionCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withRegionCodeContaining(text)`, `withRegionCodeStartingWith(text)`, `withRegionCodeEndingWith(text)`.
Field Assist: [sales_region.region_code](assist/sales_region/fields/region_code.md).

- Model: `name()` / `updateName(std::string_view)`; changed `changedName()`; evaluation `evalName()`; expression `getName()`.
- Scalar predicates: `withNameIs`, `withNameIsNot`, `withNameGreaterThan`, `withNameGreaterThanOrEqualTo`, `withNameLessThan`, `withNameLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withNameBetween(lower, upper)`, `withNameIn(std::span<const String>)`, `withNameNotIn(std::span<const String>)`, `withNameIsNull()`, `withNameIsNotNull()`.
- Projection/order/group: `selectName()`, `orderByNameAsc()`, `orderByNameDesc()`, `groupByName()`.
- Group/count: `groupByName()`, `groupByNameAs(alias)`, `groupByNameWithFunction(alias, function)`, `countName()` and `countNameAs(alias)`.
- Scalar aggregate: `sumName()` uses alias `"sum_name"`; `sumNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgName()` uses alias `"avg_name"`; `avgNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minName()` uses alias `"min_name"`; `minNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxName()` uses alias `"max_name"`; `maxNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withNameContaining(text)`, `withNameStartingWith(text)`, `withNameEndingWith(text)`.
Field Assist: [sales_region.name](assist/sales_region/fields/name.md).

- Model: `createTime()`; Managed by the generated runtime. Changed `changedCreateTime()`; evaluation `evalCreateTime()`; expression `getCreateTime()`.
- Scalar predicates: `withCreateTimeIs`, `withCreateTimeIsNot`, `withCreateTimeGreaterThan`, `withCreateTimeGreaterThanOrEqualTo`, `withCreateTimeLessThan`, `withCreateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withCreateTimeBetween(lower, upper)`, `withCreateTimeIn(std::span<const Timestamp>)`, `withCreateTimeNotIn(std::span<const Timestamp>)`, `withCreateTimeIsNull()`, `withCreateTimeIsNotNull()`.
- Projection/order/group: `selectCreateTime()`, `orderByCreateTimeAsc()`, `orderByCreateTimeDesc()`, `groupByCreateTime()`.
- Group/count: `groupByCreateTime()`, `groupByCreateTimeAs(alias)`, `groupByCreateTimeWithFunction(alias, function)`, `countCreateTime()` and `countCreateTimeAs(alias)`.
- Scalar aggregate: `sumCreateTime()` uses alias `"sum_create_time"`; `sumCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreateTime()` uses alias `"avg_create_time"`; `avgCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreateTime()` uses alias `"min_create_time"`; `minCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreateTime()` uses alias `"max_create_time"`; `maxCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_region.create_time](assist/sales_region/fields/create_time.md).

- Model: `updateTime()`; Managed by the generated runtime. Changed `changedUpdateTime()`; evaluation `evalUpdateTime()`; expression `getUpdateTime()`.
- Scalar predicates: `withUpdateTimeIs`, `withUpdateTimeIsNot`, `withUpdateTimeGreaterThan`, `withUpdateTimeGreaterThanOrEqualTo`, `withUpdateTimeLessThan`, `withUpdateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withUpdateTimeBetween(lower, upper)`, `withUpdateTimeIn(std::span<const Timestamp>)`, `withUpdateTimeNotIn(std::span<const Timestamp>)`, `withUpdateTimeIsNull()`, `withUpdateTimeIsNotNull()`.
- Projection/order/group: `selectUpdateTime()`, `orderByUpdateTimeAsc()`, `orderByUpdateTimeDesc()`, `groupByUpdateTime()`.
- Group/count: `groupByUpdateTime()`, `groupByUpdateTimeAs(alias)`, `groupByUpdateTimeWithFunction(alias, function)`, `countUpdateTime()` and `countUpdateTimeAs(alias)`.
- Scalar aggregate: `sumUpdateTime()` uses alias `"sum_update_time"`; `sumUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUpdateTime()` uses alias `"avg_update_time"`; `avgUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUpdateTime()` uses alias `"min_update_time"`; `minUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUpdateTime()` uses alias `"max_update_time"`; `maxUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_region.update_time](assist/sales_region/fields/update_time.md).

- Model: `version()`; Managed by the generated runtime. Changed `changedVersion()`; evaluation `evalVersion()`; expression `getVersion()`.
- Scalar predicates: `withVersionIs`, `withVersionIsNot`, `withVersionGreaterThan`, `withVersionGreaterThanOrEqualTo`, `withVersionLessThan`, `withVersionLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withVersionBetween(lower, upper)`, `withVersionIn(std::span<const std::int64_t>)`, `withVersionNotIn(std::span<const std::int64_t>)`, `withVersionIsNull()`, `withVersionIsNotNull()`.
- Projection/order/group: `selectVersion()`, `orderByVersionAsc()`, `orderByVersionDesc()`, `groupByVersion()`.
- Group/count: `groupByVersion()`, `groupByVersionAs(alias)`, `groupByVersionWithFunction(alias, function)`, `countVersion()` and `countVersionAs(alias)`.
- Scalar aggregate: `sumVersion()` uses alias `"sum_version"`; `sumVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgVersion()` uses alias `"avg_version"`; `avgVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minVersion()` uses alias `"min_version"`; `minVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxVersion()` uses alias `"max_version"`; `maxVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_region.version](assist/sales_region/fields/version.md).

- Model relation evaluation: `evalRetailGroup()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalRetailStoreList()`; query view handle: `retailStoreListHandle()`.
- Reverse relation: `retailStoreList()` returns SmartList<RetailStore>&; query `selectRetailStoreList()`, `selectRetailStoreListWith(RetailStoreRequest<P>)`, `withRetailStoreList(RetailStoreRequest<P>)`; expression `getRetailStoreList()`.
Field Assist: [sales_region.retail_store_list](assist/sales_region/fields/retail_store_list.md).

## RetailStore
Progressive workflows: [Write](assist/retail_store/write.md), [Query](assist/retail_store/query.md), [List page](assist/retail_store/list_page.md), [Stream](assist/retail_store/stream.md), [E reads](assist/retail_store/expression.md).

Entries: `Q.retailStores()` and `Q.retailStoresMinimal()`. Evaluation: `E::retailStore(entity)`.

Live roll-up: `source.rollUpTo...()` creates and returns the declared parent request; `source.rollUpTo...With(parent)` returns that parent's result type. Both source and parent must be unpurposed. Pass `std::move(parent)` to transfer its live publication identity; an ordinary value copy freezes its current selection. QuerySelection, SelectQuery and requests for a different model are not roll-up inputs. Later parent modifiers remain visible to the linked source, including nested roll-ups. Execution resolves live targets when first polled, not when an unpolled operation is created. All inputs retain checked Context and allocation-domain requirements; cross-domain retention requires an explicit destination copy.
Matching and scalar relation statistics: with...Matching/without...Matching and field-statistic ...As methods accept unpurposed generated requests, QuerySelection or SelectQuery values. Matching embeds the bare query but retains complete filter metadata; its descriptor always comes from the declared relationship target. Field statistics materialize the selection before adding the aggregate, preserving the original fresh-selection options boundary. SQLite errors for unsupported statistical functions remain errors. Generated multi-step modifiers publish their complete operation metadata together after successful completion.
Relation analysis inputs: facetBy...As/AsWithOptions, groupBy...With/WithDetailsFrom, count...With, statsFrom.../As and reverse groupBy...WithDetails accept unpurposed generated requests, QuerySelection and SelectQuery values. Capture preserves complete selection metadata and snapshots without executing a child executor. Requests must share the checked Context binding; all inputs require the destination allocation domain or an explicit destination copy, including User-to-Global capture. Facet children need a nonblank comment at execution. Matching, roll-up and field-statistic methods retain separate conversion contracts.
Relation selection: `select...With(child)` accepts unpurposed requests from the same or another generated domain, or explicit QuerySelection/SelectQuery values. The runtime captures the materialized selection, including its options, without invoking a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Value inputs are kernel borrows and must remain alive through capture. Target-specific request overloads delegate to the same runtime capture and lifetime checks.
Child enhancement: `enhanceChild(child)` accepts an unpurposed request from the same or another generated domain, or explicit QuerySelection/SelectQuery values. It snapshots the complete selection and options without executing a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Ordinary wrapper captures preserve binding checks; explicit core values follow the kernel borrow contract.
Inheritance/query metadata: `matchTypes(types)` accepts Value spans and constrained input ranges, snapshots values into the bound Context and consumes single-pass ranges once. `withTypeGroup()`, `enhanceChild(request)`, `enhanceChildrenIfNeeded()` and `Q.retailStoresWithChildren()`. The with-children entry clears slicing, includes self fields and descendants, and does not apply the default live-version filter.

Entity helpers: `RetailStore::withId(user_context, id)` constructs a U64 Value in the explicit UserContext domain. `isLoaded(field)` reads scalar/relation availability; `setLoadState(state)` copies into the model's allocation domain and validates its indexed layout before replacement. An incompatible layout throws and preserves the old state; changing availability does not change field values or stage mutations.

Readonly runtime identity: `runtimeType()` reports the admitted next subtype or this model's static identity. A parent query still returns its declared C++ model; this hint does not select another repository, Checker or mutation owner. `Type` is validated before native fields and is omitted from ordinary dynamic properties and mutation values. Only the native view and its declared direct children are accepted; a deeper descendant is not a direct view. Missing/ordinary NULL retains no hint; wrong types and unknown names fail explicitly. JSON presentation retains an installed hint. Copies and shared-graph attachment preserve the loaded view; Context lifetime and explicit destination-copy requirements still apply.
General query: `withDeletedRows()`, `deletedRowsOnly()`, `appendSearchCriteria(expr)` and `filterProperty(left, FieldOperator, right)` preserve the source filter rules. `pageOffset(offset, size)`, `pageNumber(number, size)`, `pageDefault(number)`, `offsetOnly(offset)` and `top(size)` are available before/after purpose. Field `unselect...` methods preserve independent aliases; raw SQL methods follow the source explicit trusted-segment API and require application-controlled SQL.

Generic scalar criteria: the field's predicate prefix accepts `(FieldOperator, inputs)` where inputs is a range of values convertible to core Value. `create...Criteria(op, inputs)` is a const method on a bound request and returns `Ref<Expr>` in its allocation scope; append it with `appendSearchCriteria(criteria)` without another Context argument. Foreign UserContext IDs are rejected; use an explicit destination copy. Before/After and BetweenRange helpers retain source comparison and inclusive range semantics. These helpers are not generated for version, Boolean, object-reference or Business-ID fields where the original template omits them.

Scalar membership: source-supported `...In(inputs)` and `...NotIn(inputs)` accept input ranges whose elements convert to core Value, including arrays, vectors, spans and single-pass ranges. Values are copied into the bound request's allocator. Existing typed span overloads remain. The generic range overloads are omitted for Boolean, version, object-reference and Business-ID fields; Business-ID methods keep their distinct typed values. Neither route adds another Context argument.
Scalar comparisons: ordinary scalar Is/IsNot and non-ID ordered/Between methods also accept values constructible as core Value. Between can use independently typed lower/upper operands. Existing field-typed overloads remain, and the new overloads copy payloads into the bound allocator. Boolean/version/object-reference/Business-ID fields retain their separate contracts; unsupported values fail in constraints.
Text predicates: source-selected sound-like methods accept Value-constructible operands as well as text. Contains/start/end variants keep their text-only inputs. Generic sound-like overloads are omitted for large-text/password/Business-ID fields. Optional values are not implicitly converted to Value; use an explicit supported Value NULL or TypedNull when the intended criterion needs NULL. Numeric select...WithFunction helpers construct aggregate projections, and unselect removes the plain/raw field projection while preserving independent aliases and aggregates. SQLite rejects unsupported aggregate functions. SQLite rejects deferred GBK collation explicitly.
Current request state: `coreQuery()` returns an independent bare core snapshot; `query()` retains the integrated C++ representation. `queryOptions()` and `selection()` capture complete allocator-aware state. `std::move(request).intoQuery()` consumes the complete selection, applying options and child enhancements as in Rust 8.2.0. A consumed request rejects access. Destroy captured values before their Context closes, or explicitly deep-copy them into a destination scope; none of these operations extends Context lifetime or grants execution authority.
Relationship analysis: forward `groupBy...With(child)`, `groupBy...WithDetails()` and `groupBy...WithDetailsFrom(child)` use matching object queries. Forward/reverse `have...`, `haveNo...`, `with...Matching(child)` and `without...Matching(child)` preserve source membership semantics. Reverse collection `count...`, `count...As(alias)`, `count...With(alias, child)`, `statsFrom...As(alias, child)` and centrally named field aggregates attach results during executeForList/One/Page. executeForRows retains requested object grouping, relation aggregates, child enhancements and continuous aggregates through the shared row-enhancement runtime. Facets retain their separate execution contract.

Facet: `facetBySalesRegionAs(name, child)` defaults to all facets; `facetBySalesRegionAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Current aggregation: `groupBy`, `count`, `countAs`, typed field aggregates, `having`, `addAggregate` and selected-result ordering delegate to the shared runtime. SQLite implements the qualified standard-deviation, variance and bitwise kernels. Unsupported functions and deferred GBK collation fail explicitly. Read aggregate rows through `executeForRows(user_context)`; cache methods retain their source metadata and do not install an external cache integration.
Execution: `executeForCount(user_context)` returns an unsliced count; `executeForExists(user_context)` retains the query offset and limits to one compact row; `executeForFirst(user_context)` has the same first-or-empty contract as `executeForOne`. `executeForPage(user_context, offset, limit)` returns a typed list with total count. These methods require purpose and nonblank comment; only UserContext supplies runtime dependencies.

Typed JSON presentation: after `module(user_context).apply_to(user_context)`, decode with `user_context.decode_json_entity<RetailStore>(value)` or `user_context.decode_json_entities<RetailStore>(array)`. Both return Result and delegate to the shared installed-metadata runtime. Read back with `std::move(entity).into_json(user_context.memory_resource())`; nested loaded views preserve omitted fields, NULL and empty lists. Input cannot authorize a save or replace authoritative database loading. Persistent # fields and incoming runtime state are rejected.

Dynamic JSON: `filterWithJson(text)` applies model-aware self/foreign-key filters, dotted forward/reverse relation membership, `_orderBy`, `_start`, `_size`, `_pageSize` and `_page`. Read the [value and control rules](#dynamic-json-value-and-control-rules) before composing filters: array shape and first-element type select the operator, and unknown fields add no restriction.

Result adaptation: `returnType<Model>()` changes decoding and keeps the source query identity, projections and Context. `newEntity(user_context)` still creates RetailStore. Result fields require appropriate projections/enhancements; adaptation does not load fields or issue SQL.

Current creation: `newEntity(user_context)` reserves a typed identity before constructing and binding the new model mutation state. Allocation failure propagates before construction. The source model retains its declared ID namespace and Context graph. Creation does not save or authorize persistence.
Fix provenance: where a model declares Context-root, Business-ID or clock fixes, Fix evidence identifies the canonical model independently of descriptor overrides. The generated Checker passes that same model identity to Business-ID allocation. Context-root assignments remain owned by trusted Context/Checker setup.

Request result markers: `returnType<T>()` accepts a non-Entity marker for request construction, inspection and composition without allocating a T. All execution methods, including compact rows/count/exists, and `newEntity(user_context)` require an Entity result. Restore an Entity marker before purpose/execution; source identity, Context binding and explicit destination-copy rules remain unchanged.

- Model: `id()`; Managed by the generated runtime. Changed `changedId()`; evaluation `evalId()`; expression `getId()`.
- Scalar predicates: `withIdIs`, `withIdIsNot`, `withIdGreaterThan`, `withIdGreaterThanOrEqualTo`, `withIdLessThan`, `withIdLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withIdBetween(lower, upper)`, `withIdIn(std::span<const std::uint64_t>)`, `withIdNotIn(std::span<const std::uint64_t>)`, `withIdIsNull()`, `withIdIsNotNull()`.
- Projection/order/group: `selectId()`, `orderByIdAsc()`, `orderByIdDesc()`, `groupById()`.
- Group/count: `groupById()`, `groupByIdAs(alias)`, `groupByIdWithFunction(alias, function)`, `countId()` and `countIdAs(alias)`.
- Scalar aggregate: `sumId()` uses alias `"sum_id"`; `sumIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgId()` uses alias `"avg_id"`; `avgIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minId()` uses alias `"min_id"`; `minIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxId()` uses alias `"max_id"`; `maxIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [retail_store.id](assist/retail_store/fields/id.md).

- Model: `salesRegionId()` / `updateSalesRegionId(const std::uint64_t&)`; changed `changedSalesRegionId()`; evaluation `evalSalesRegionId()`; expression `getSalesRegionId()`.
- Scalar predicates: `withSalesRegionIs`, `withSalesRegionIsNot`, `withSalesRegionGreaterThan`, `withSalesRegionGreaterThanOrEqualTo`, `withSalesRegionLessThan`, `withSalesRegionLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withSalesRegionBetween(lower, upper)`, `withSalesRegionIn(std::span<const std::uint64_t>)`, `withSalesRegionNotIn(std::span<const std::uint64_t>)`, `withSalesRegionIsNull()`, `withSalesRegionIsNotNull()`.
- Projection/order/group: `selectSalesRegionId()`, `orderBySalesRegionIdAsc()`, `orderBySalesRegionIdDesc()`, `groupBySalesRegion()`.
- Group/count: `groupBySalesRegion()`, `groupBySalesRegionAs(alias)`, `groupBySalesRegionWithFunction(alias, function)`, `countSalesRegion()` and `countSalesRegionAs(alias)`.
- Forward relation: `salesRegion()` returns const SalesRegion*, `updateSalesRegion(const SalesRegion&)`; query `selectSalesRegion()`, `selectSalesRegionWith(SalesRegionRequest<P>)`, `withSalesRegion(SalesRegionRequest<P>)`; expression `getSalesRegion()`.
Field Assist: [retail_store.sales_region](assist/retail_store/fields/sales_region.md).

- Model: `storeCode()` / `updateStoreCode(std::string_view)`; changed `changedStoreCode()`; evaluation `evalStoreCode()`; expression `getStoreCode()`.
- Scalar predicates: `withStoreCodeIs`, `withStoreCodeIsNot`, `withStoreCodeGreaterThan`, `withStoreCodeGreaterThanOrEqualTo`, `withStoreCodeLessThan`, `withStoreCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withStoreCodeBetween(lower, upper)`, `withStoreCodeIn(std::span<const String>)`, `withStoreCodeNotIn(std::span<const String>)`, `withStoreCodeIsNull()`, `withStoreCodeIsNotNull()`.
- Projection/order/group: `selectStoreCode()`, `orderByStoreCodeAsc()`, `orderByStoreCodeDesc()`, `groupByStoreCode()`.
- Group/count: `groupByStoreCode()`, `groupByStoreCodeAs(alias)`, `groupByStoreCodeWithFunction(alias, function)`, `countStoreCode()` and `countStoreCodeAs(alias)`.
- Scalar aggregate: `sumStoreCode()` uses alias `"sum_store_code"`; `sumStoreCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgStoreCode()` uses alias `"avg_store_code"`; `avgStoreCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minStoreCode()` uses alias `"min_store_code"`; `minStoreCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxStoreCode()` uses alias `"max_store_code"`; `maxStoreCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withStoreCodeContaining(text)`, `withStoreCodeStartingWith(text)`, `withStoreCodeEndingWith(text)`.
Field Assist: [retail_store.store_code](assist/retail_store/fields/store_code.md).

- Model: `name()` / `updateName(std::string_view)`; changed `changedName()`; evaluation `evalName()`; expression `getName()`.
- Scalar predicates: `withNameIs`, `withNameIsNot`, `withNameGreaterThan`, `withNameGreaterThanOrEqualTo`, `withNameLessThan`, `withNameLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withNameBetween(lower, upper)`, `withNameIn(std::span<const String>)`, `withNameNotIn(std::span<const String>)`, `withNameIsNull()`, `withNameIsNotNull()`.
- Projection/order/group: `selectName()`, `orderByNameAsc()`, `orderByNameDesc()`, `groupByName()`.
- Group/count: `groupByName()`, `groupByNameAs(alias)`, `groupByNameWithFunction(alias, function)`, `countName()` and `countNameAs(alias)`.
- Scalar aggregate: `sumName()` uses alias `"sum_name"`; `sumNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgName()` uses alias `"avg_name"`; `avgNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minName()` uses alias `"min_name"`; `minNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxName()` uses alias `"max_name"`; `maxNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withNameContaining(text)`, `withNameStartingWith(text)`, `withNameEndingWith(text)`.
Field Assist: [retail_store.name](assist/retail_store/fields/name.md).

- Model: `floorSqm()` / `updateFloorSqm(const std::int64_t&)`; changed `changedFloorSqm()`; evaluation `evalFloorSqm()`; expression `getFloorSqm()`.
- Scalar predicates: `withFloorSqmIs`, `withFloorSqmIsNot`, `withFloorSqmGreaterThan`, `withFloorSqmGreaterThanOrEqualTo`, `withFloorSqmLessThan`, `withFloorSqmLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withFloorSqmBetween(lower, upper)`, `withFloorSqmIn(std::span<const std::int64_t>)`, `withFloorSqmNotIn(std::span<const std::int64_t>)`, `withFloorSqmIsNull()`, `withFloorSqmIsNotNull()`.
- Projection/order/group: `selectFloorSqm()`, `orderByFloorSqmAsc()`, `orderByFloorSqmDesc()`, `groupByFloorSqm()`.
- Group/count: `groupByFloorSqm()`, `groupByFloorSqmAs(alias)`, `groupByFloorSqmWithFunction(alias, function)`, `countFloorSqm()` and `countFloorSqmAs(alias)`.
- Scalar aggregate: `sumFloorSqm()` uses alias `"sum_floor_sqm"`; `sumFloorSqmAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgFloorSqm()` uses alias `"avg_floor_sqm"`; `avgFloorSqmAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minFloorSqm()` uses alias `"min_floor_sqm"`; `minFloorSqmAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxFloorSqm()` uses alias `"max_floor_sqm"`; `maxFloorSqmAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationFloorSqm()` and `standardDeviationFloorSqmAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationFloorSqm()` and `squareRootOfPopulationStandardDeviationFloorSqmAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceFloorSqm()` and `sampleVarianceFloorSqmAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceFloorSqm()` and `samplePopulationVarianceFloorSqmAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [retail_store.floor_sqm](assist/retail_store/fields/floor_sqm.md).

- Model: `createTime()`; Managed by the generated runtime. Changed `changedCreateTime()`; evaluation `evalCreateTime()`; expression `getCreateTime()`.
- Scalar predicates: `withCreateTimeIs`, `withCreateTimeIsNot`, `withCreateTimeGreaterThan`, `withCreateTimeGreaterThanOrEqualTo`, `withCreateTimeLessThan`, `withCreateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withCreateTimeBetween(lower, upper)`, `withCreateTimeIn(std::span<const Timestamp>)`, `withCreateTimeNotIn(std::span<const Timestamp>)`, `withCreateTimeIsNull()`, `withCreateTimeIsNotNull()`.
- Projection/order/group: `selectCreateTime()`, `orderByCreateTimeAsc()`, `orderByCreateTimeDesc()`, `groupByCreateTime()`.
- Group/count: `groupByCreateTime()`, `groupByCreateTimeAs(alias)`, `groupByCreateTimeWithFunction(alias, function)`, `countCreateTime()` and `countCreateTimeAs(alias)`.
- Scalar aggregate: `sumCreateTime()` uses alias `"sum_create_time"`; `sumCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreateTime()` uses alias `"avg_create_time"`; `avgCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreateTime()` uses alias `"min_create_time"`; `minCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreateTime()` uses alias `"max_create_time"`; `maxCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [retail_store.create_time](assist/retail_store/fields/create_time.md).

- Model: `updateTime()`; Managed by the generated runtime. Changed `changedUpdateTime()`; evaluation `evalUpdateTime()`; expression `getUpdateTime()`.
- Scalar predicates: `withUpdateTimeIs`, `withUpdateTimeIsNot`, `withUpdateTimeGreaterThan`, `withUpdateTimeGreaterThanOrEqualTo`, `withUpdateTimeLessThan`, `withUpdateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withUpdateTimeBetween(lower, upper)`, `withUpdateTimeIn(std::span<const Timestamp>)`, `withUpdateTimeNotIn(std::span<const Timestamp>)`, `withUpdateTimeIsNull()`, `withUpdateTimeIsNotNull()`.
- Projection/order/group: `selectUpdateTime()`, `orderByUpdateTimeAsc()`, `orderByUpdateTimeDesc()`, `groupByUpdateTime()`.
- Group/count: `groupByUpdateTime()`, `groupByUpdateTimeAs(alias)`, `groupByUpdateTimeWithFunction(alias, function)`, `countUpdateTime()` and `countUpdateTimeAs(alias)`.
- Scalar aggregate: `sumUpdateTime()` uses alias `"sum_update_time"`; `sumUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUpdateTime()` uses alias `"avg_update_time"`; `avgUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUpdateTime()` uses alias `"min_update_time"`; `minUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUpdateTime()` uses alias `"max_update_time"`; `maxUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [retail_store.update_time](assist/retail_store/fields/update_time.md).

- Model: `version()`; Managed by the generated runtime. Changed `changedVersion()`; evaluation `evalVersion()`; expression `getVersion()`.
- Scalar predicates: `withVersionIs`, `withVersionIsNot`, `withVersionGreaterThan`, `withVersionGreaterThanOrEqualTo`, `withVersionLessThan`, `withVersionLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withVersionBetween(lower, upper)`, `withVersionIn(std::span<const std::int64_t>)`, `withVersionNotIn(std::span<const std::int64_t>)`, `withVersionIsNull()`, `withVersionIsNotNull()`.
- Projection/order/group: `selectVersion()`, `orderByVersionAsc()`, `orderByVersionDesc()`, `groupByVersion()`.
- Group/count: `groupByVersion()`, `groupByVersionAs(alias)`, `groupByVersionWithFunction(alias, function)`, `countVersion()` and `countVersionAs(alias)`.
- Scalar aggregate: `sumVersion()` uses alias `"sum_version"`; `sumVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgVersion()` uses alias `"avg_version"`; `avgVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minVersion()` uses alias `"min_version"`; `minVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxVersion()` uses alias `"max_version"`; `maxVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [retail_store.version](assist/retail_store/fields/version.md).

- Model relation evaluation: `evalSalesRegion()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalSalesOrderList()`; query view handle: `salesOrderListHandle()`.
- Reverse relation: `salesOrderList()` returns SmartList<SalesOrder>&; query `selectSalesOrderList()`, `selectSalesOrderListWith(SalesOrderRequest<P>)`, `withSalesOrderList(SalesOrderRequest<P>)`; expression `getSalesOrderList()`.
Field Assist: [retail_store.sales_order_list](assist/retail_store/fields/sales_order_list.md).

## MemberAccount
Progressive workflows: [Write](assist/member_account/write.md), [Query](assist/member_account/query.md), [List page](assist/member_account/list_page.md), [Stream](assist/member_account/stream.md), [E reads](assist/member_account/expression.md).

Entries: `Q.memberAccounts()` and `Q.memberAccountsMinimal()`. Evaluation: `E::memberAccount(entity)`.

Live roll-up: `source.rollUpTo...()` creates and returns the declared parent request; `source.rollUpTo...With(parent)` returns that parent's result type. Both source and parent must be unpurposed. Pass `std::move(parent)` to transfer its live publication identity; an ordinary value copy freezes its current selection. QuerySelection, SelectQuery and requests for a different model are not roll-up inputs. Later parent modifiers remain visible to the linked source, including nested roll-ups. Execution resolves live targets when first polled, not when an unpolled operation is created. All inputs retain checked Context and allocation-domain requirements; cross-domain retention requires an explicit destination copy.
Matching and scalar relation statistics: with...Matching/without...Matching and field-statistic ...As methods accept unpurposed generated requests, QuerySelection or SelectQuery values. Matching embeds the bare query but retains complete filter metadata; its descriptor always comes from the declared relationship target. Field statistics materialize the selection before adding the aggregate, preserving the original fresh-selection options boundary. SQLite errors for unsupported statistical functions remain errors. Generated multi-step modifiers publish their complete operation metadata together after successful completion.
Relation analysis inputs: facetBy...As/AsWithOptions, groupBy...With/WithDetailsFrom, count...With, statsFrom.../As and reverse groupBy...WithDetails accept unpurposed generated requests, QuerySelection and SelectQuery values. Capture preserves complete selection metadata and snapshots without executing a child executor. Requests must share the checked Context binding; all inputs require the destination allocation domain or an explicit destination copy, including User-to-Global capture. Facet children need a nonblank comment at execution. Matching, roll-up and field-statistic methods retain separate conversion contracts.
Relation selection: `select...With(child)` accepts unpurposed requests from the same or another generated domain, or explicit QuerySelection/SelectQuery values. The runtime captures the materialized selection, including its options, without invoking a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Value inputs are kernel borrows and must remain alive through capture. Target-specific request overloads delegate to the same runtime capture and lifetime checks.
Child enhancement: `enhanceChild(child)` accepts an unpurposed request from the same or another generated domain, or explicit QuerySelection/SelectQuery values. It snapshots the complete selection and options without executing a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Ordinary wrapper captures preserve binding checks; explicit core values follow the kernel borrow contract.
Inheritance/query metadata: `matchTypes(types)` accepts Value spans and constrained input ranges, snapshots values into the bound Context and consumes single-pass ranges once. `withTypeGroup()`, `enhanceChild(request)`, `enhanceChildrenIfNeeded()` and `Q.memberAccountsWithChildren()`. The with-children entry clears slicing, includes self fields and descendants, and does not apply the default live-version filter.

Entity helpers: `MemberAccount::withId(user_context, id)` constructs a U64 Value in the explicit UserContext domain. `isLoaded(field)` reads scalar/relation availability; `setLoadState(state)` copies into the model's allocation domain and validates its indexed layout before replacement. An incompatible layout throws and preserves the old state; changing availability does not change field values or stage mutations.

Readonly runtime identity: `runtimeType()` reports the admitted next subtype or this model's static identity. A parent query still returns its declared C++ model; this hint does not select another repository, Checker or mutation owner. `Type` is validated before native fields and is omitted from ordinary dynamic properties and mutation values. Only the native view and its declared direct children are accepted; a deeper descendant is not a direct view. Missing/ordinary NULL retains no hint; wrong types and unknown names fail explicitly. JSON presentation retains an installed hint. Copies and shared-graph attachment preserve the loaded view; Context lifetime and explicit destination-copy requirements still apply.
General query: `withDeletedRows()`, `deletedRowsOnly()`, `appendSearchCriteria(expr)` and `filterProperty(left, FieldOperator, right)` preserve the source filter rules. `pageOffset(offset, size)`, `pageNumber(number, size)`, `pageDefault(number)`, `offsetOnly(offset)` and `top(size)` are available before/after purpose. Field `unselect...` methods preserve independent aliases; raw SQL methods follow the source explicit trusted-segment API and require application-controlled SQL.

Generic scalar criteria: the field's predicate prefix accepts `(FieldOperator, inputs)` where inputs is a range of values convertible to core Value. `create...Criteria(op, inputs)` is a const method on a bound request and returns `Ref<Expr>` in its allocation scope; append it with `appendSearchCriteria(criteria)` without another Context argument. Foreign UserContext IDs are rejected; use an explicit destination copy. Before/After and BetweenRange helpers retain source comparison and inclusive range semantics. These helpers are not generated for version, Boolean, object-reference or Business-ID fields where the original template omits them.

Scalar membership: source-supported `...In(inputs)` and `...NotIn(inputs)` accept input ranges whose elements convert to core Value, including arrays, vectors, spans and single-pass ranges. Values are copied into the bound request's allocator. Existing typed span overloads remain. The generic range overloads are omitted for Boolean, version, object-reference and Business-ID fields; Business-ID methods keep their distinct typed values. Neither route adds another Context argument.
Scalar comparisons: ordinary scalar Is/IsNot and non-ID ordered/Between methods also accept values constructible as core Value. Between can use independently typed lower/upper operands. Existing field-typed overloads remain, and the new overloads copy payloads into the bound allocator. Boolean/version/object-reference/Business-ID fields retain their separate contracts; unsupported values fail in constraints.
Text predicates: source-selected sound-like methods accept Value-constructible operands as well as text. Contains/start/end variants keep their text-only inputs. Generic sound-like overloads are omitted for large-text/password/Business-ID fields. Optional values are not implicitly converted to Value; use an explicit supported Value NULL or TypedNull when the intended criterion needs NULL. Numeric select...WithFunction helpers construct aggregate projections, and unselect removes the plain/raw field projection while preserving independent aliases and aggregates. SQLite rejects unsupported aggregate functions. SQLite rejects deferred GBK collation explicitly.
Current request state: `coreQuery()` returns an independent bare core snapshot; `query()` retains the integrated C++ representation. `queryOptions()` and `selection()` capture complete allocator-aware state. `std::move(request).intoQuery()` consumes the complete selection, applying options and child enhancements as in Rust 8.2.0. A consumed request rejects access. Destroy captured values before their Context closes, or explicitly deep-copy them into a destination scope; none of these operations extends Context lifetime or grants execution authority.
Relationship analysis: forward `groupBy...With(child)`, `groupBy...WithDetails()` and `groupBy...WithDetailsFrom(child)` use matching object queries. Forward/reverse `have...`, `haveNo...`, `with...Matching(child)` and `without...Matching(child)` preserve source membership semantics. Reverse collection `count...`, `count...As(alias)`, `count...With(alias, child)`, `statsFrom...As(alias, child)` and centrally named field aggregates attach results during executeForList/One/Page. executeForRows retains requested object grouping, relation aggregates, child enhancements and continuous aggregates through the shared row-enhancement runtime. Facets retain their separate execution contract.

Facet: `facetByRetailGroupAs(name, child)` defaults to all facets; `facetByRetailGroupAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Current aggregation: `groupBy`, `count`, `countAs`, typed field aggregates, `having`, `addAggregate` and selected-result ordering delegate to the shared runtime. SQLite implements the qualified standard-deviation, variance and bitwise kernels. Unsupported functions and deferred GBK collation fail explicitly. Read aggregate rows through `executeForRows(user_context)`; cache methods retain their source metadata and do not install an external cache integration.
Execution: `executeForCount(user_context)` returns an unsliced count; `executeForExists(user_context)` retains the query offset and limits to one compact row; `executeForFirst(user_context)` has the same first-or-empty contract as `executeForOne`. `executeForPage(user_context, offset, limit)` returns a typed list with total count. These methods require purpose and nonblank comment; only UserContext supplies runtime dependencies.

Typed JSON presentation: after `module(user_context).apply_to(user_context)`, decode with `user_context.decode_json_entity<MemberAccount>(value)` or `user_context.decode_json_entities<MemberAccount>(array)`. Both return Result and delegate to the shared installed-metadata runtime. Read back with `std::move(entity).into_json(user_context.memory_resource())`; nested loaded views preserve omitted fields, NULL and empty lists. Input cannot authorize a save or replace authoritative database loading. Persistent # fields and incoming runtime state are rejected.

Dynamic JSON: `filterWithJson(text)` applies model-aware self/foreign-key filters, dotted forward/reverse relation membership, `_orderBy`, `_start`, `_size`, `_pageSize` and `_page`. Read the [value and control rules](#dynamic-json-value-and-control-rules) before composing filters: array shape and first-element type select the operator, and unknown fields add no restriction.

Result adaptation: `returnType<Model>()` changes decoding and keeps the source query identity, projections and Context. `newEntity(user_context)` still creates MemberAccount. Result fields require appropriate projections/enhancements; adaptation does not load fields or issue SQL.

Current creation: `newEntity(user_context)` reserves a typed identity before constructing and binding the new model mutation state. Allocation failure propagates before construction. The source model retains its declared ID namespace and Context graph. Creation does not save or authorize persistence.
Fix provenance: where a model declares Context-root, Business-ID or clock fixes, Fix evidence identifies the canonical model independently of descriptor overrides. The generated Checker passes that same model identity to Business-ID allocation. Context-root assignments remain owned by trusted Context/Checker setup.

Request result markers: `returnType<T>()` accepts a non-Entity marker for request construction, inspection and composition without allocating a T. All execution methods, including compact rows/count/exists, and `newEntity(user_context)` require an Entity result. Restore an Entity marker before purpose/execution; source identity, Context binding and explicit destination-copy rules remain unchanged.

- Model: `id()`; Managed by the generated runtime. Changed `changedId()`; evaluation `evalId()`; expression `getId()`.
- Scalar predicates: `withIdIs`, `withIdIsNot`, `withIdGreaterThan`, `withIdGreaterThanOrEqualTo`, `withIdLessThan`, `withIdLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withIdBetween(lower, upper)`, `withIdIn(std::span<const std::uint64_t>)`, `withIdNotIn(std::span<const std::uint64_t>)`, `withIdIsNull()`, `withIdIsNotNull()`.
- Projection/order/group: `selectId()`, `orderByIdAsc()`, `orderByIdDesc()`, `groupById()`.
- Group/count: `groupById()`, `groupByIdAs(alias)`, `groupByIdWithFunction(alias, function)`, `countId()` and `countIdAs(alias)`.
- Scalar aggregate: `sumId()` uses alias `"sum_id"`; `sumIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgId()` uses alias `"avg_id"`; `avgIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minId()` uses alias `"min_id"`; `minIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxId()` uses alias `"max_id"`; `maxIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [member_account.id](assist/member_account/fields/id.md).

- Model: `retailGroupId()` / `updateRetailGroupId(const std::uint64_t&)`; changed `changedRetailGroupId()`; evaluation `evalRetailGroupId()`; expression `getRetailGroupId()`.
- Scalar predicates: `withRetailGroupIs`, `withRetailGroupIsNot`, `withRetailGroupGreaterThan`, `withRetailGroupGreaterThanOrEqualTo`, `withRetailGroupLessThan`, `withRetailGroupLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withRetailGroupBetween(lower, upper)`, `withRetailGroupIn(std::span<const std::uint64_t>)`, `withRetailGroupNotIn(std::span<const std::uint64_t>)`, `withRetailGroupIsNull()`, `withRetailGroupIsNotNull()`.
- Projection/order/group: `selectRetailGroupId()`, `orderByRetailGroupIdAsc()`, `orderByRetailGroupIdDesc()`, `groupByRetailGroup()`.
- Group/count: `groupByRetailGroup()`, `groupByRetailGroupAs(alias)`, `groupByRetailGroupWithFunction(alias, function)`, `countRetailGroup()` and `countRetailGroupAs(alias)`.
- Forward relation: `retailGroup()` returns const RetailGroup*, `updateRetailGroup(const RetailGroup&)`; query `selectRetailGroup()`, `selectRetailGroupWith(RetailGroupRequest<P>)`, `withRetailGroup(RetailGroupRequest<P>)`; expression `getRetailGroup()`.
Field Assist: [member_account.retail_group](assist/member_account/fields/retail_group.md).

- Model: `memberCode()` / `updateMemberCode(std::string_view)`; changed `changedMemberCode()`; evaluation `evalMemberCode()`; expression `getMemberCode()`.
- Scalar predicates: `withMemberCodeIs`, `withMemberCodeIsNot`, `withMemberCodeGreaterThan`, `withMemberCodeGreaterThanOrEqualTo`, `withMemberCodeLessThan`, `withMemberCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withMemberCodeBetween(lower, upper)`, `withMemberCodeIn(std::span<const String>)`, `withMemberCodeNotIn(std::span<const String>)`, `withMemberCodeIsNull()`, `withMemberCodeIsNotNull()`.
- Projection/order/group: `selectMemberCode()`, `orderByMemberCodeAsc()`, `orderByMemberCodeDesc()`, `groupByMemberCode()`.
- Group/count: `groupByMemberCode()`, `groupByMemberCodeAs(alias)`, `groupByMemberCodeWithFunction(alias, function)`, `countMemberCode()` and `countMemberCodeAs(alias)`.
- Scalar aggregate: `sumMemberCode()` uses alias `"sum_member_code"`; `sumMemberCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgMemberCode()` uses alias `"avg_member_code"`; `avgMemberCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minMemberCode()` uses alias `"min_member_code"`; `minMemberCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxMemberCode()` uses alias `"max_member_code"`; `maxMemberCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withMemberCodeContaining(text)`, `withMemberCodeStartingWith(text)`, `withMemberCodeEndingWith(text)`.
Field Assist: [member_account.member_code](assist/member_account/fields/member_code.md).

- Model: `createTime()`; Managed by the generated runtime. Changed `changedCreateTime()`; evaluation `evalCreateTime()`; expression `getCreateTime()`.
- Scalar predicates: `withCreateTimeIs`, `withCreateTimeIsNot`, `withCreateTimeGreaterThan`, `withCreateTimeGreaterThanOrEqualTo`, `withCreateTimeLessThan`, `withCreateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withCreateTimeBetween(lower, upper)`, `withCreateTimeIn(std::span<const Timestamp>)`, `withCreateTimeNotIn(std::span<const Timestamp>)`, `withCreateTimeIsNull()`, `withCreateTimeIsNotNull()`.
- Projection/order/group: `selectCreateTime()`, `orderByCreateTimeAsc()`, `orderByCreateTimeDesc()`, `groupByCreateTime()`.
- Group/count: `groupByCreateTime()`, `groupByCreateTimeAs(alias)`, `groupByCreateTimeWithFunction(alias, function)`, `countCreateTime()` and `countCreateTimeAs(alias)`.
- Scalar aggregate: `sumCreateTime()` uses alias `"sum_create_time"`; `sumCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreateTime()` uses alias `"avg_create_time"`; `avgCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreateTime()` uses alias `"min_create_time"`; `minCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreateTime()` uses alias `"max_create_time"`; `maxCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [member_account.create_time](assist/member_account/fields/create_time.md).

- Model: `updateTime()`; Managed by the generated runtime. Changed `changedUpdateTime()`; evaluation `evalUpdateTime()`; expression `getUpdateTime()`.
- Scalar predicates: `withUpdateTimeIs`, `withUpdateTimeIsNot`, `withUpdateTimeGreaterThan`, `withUpdateTimeGreaterThanOrEqualTo`, `withUpdateTimeLessThan`, `withUpdateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withUpdateTimeBetween(lower, upper)`, `withUpdateTimeIn(std::span<const Timestamp>)`, `withUpdateTimeNotIn(std::span<const Timestamp>)`, `withUpdateTimeIsNull()`, `withUpdateTimeIsNotNull()`.
- Projection/order/group: `selectUpdateTime()`, `orderByUpdateTimeAsc()`, `orderByUpdateTimeDesc()`, `groupByUpdateTime()`.
- Group/count: `groupByUpdateTime()`, `groupByUpdateTimeAs(alias)`, `groupByUpdateTimeWithFunction(alias, function)`, `countUpdateTime()` and `countUpdateTimeAs(alias)`.
- Scalar aggregate: `sumUpdateTime()` uses alias `"sum_update_time"`; `sumUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUpdateTime()` uses alias `"avg_update_time"`; `avgUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUpdateTime()` uses alias `"min_update_time"`; `minUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUpdateTime()` uses alias `"max_update_time"`; `maxUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [member_account.update_time](assist/member_account/fields/update_time.md).

- Model: `version()`; Managed by the generated runtime. Changed `changedVersion()`; evaluation `evalVersion()`; expression `getVersion()`.
- Scalar predicates: `withVersionIs`, `withVersionIsNot`, `withVersionGreaterThan`, `withVersionGreaterThanOrEqualTo`, `withVersionLessThan`, `withVersionLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withVersionBetween(lower, upper)`, `withVersionIn(std::span<const std::int64_t>)`, `withVersionNotIn(std::span<const std::int64_t>)`, `withVersionIsNull()`, `withVersionIsNotNull()`.
- Projection/order/group: `selectVersion()`, `orderByVersionAsc()`, `orderByVersionDesc()`, `groupByVersion()`.
- Group/count: `groupByVersion()`, `groupByVersionAs(alias)`, `groupByVersionWithFunction(alias, function)`, `countVersion()` and `countVersionAs(alias)`.
- Scalar aggregate: `sumVersion()` uses alias `"sum_version"`; `sumVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgVersion()` uses alias `"avg_version"`; `avgVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minVersion()` uses alias `"min_version"`; `minVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxVersion()` uses alias `"max_version"`; `maxVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [member_account.version](assist/member_account/fields/version.md).

- Model relation evaluation: `evalRetailGroup()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalSalesOrderList()`; query view handle: `salesOrderListHandle()`.
- Reverse relation: `salesOrderList()` returns SmartList<SalesOrder>&; query `selectSalesOrderList()`, `selectSalesOrderListWith(SalesOrderRequest<P>)`, `withSalesOrderList(SalesOrderRequest<P>)`; expression `getSalesOrderList()`.
Field Assist: [member_account.sales_order_list](assist/member_account/fields/sales_order_list.md).

## ProductCategory
Progressive workflows: [Write](assist/product_category/write.md), [Query](assist/product_category/query.md), [List page](assist/product_category/list_page.md), [Stream](assist/product_category/stream.md), [E reads](assist/product_category/expression.md).

Entries: `Q.productCategories()` and `Q.productCategoriesMinimal()`. Evaluation: `E::productCategory(entity)`.

Live roll-up: `source.rollUpTo...()` creates and returns the declared parent request; `source.rollUpTo...With(parent)` returns that parent's result type. Both source and parent must be unpurposed. Pass `std::move(parent)` to transfer its live publication identity; an ordinary value copy freezes its current selection. QuerySelection, SelectQuery and requests for a different model are not roll-up inputs. Later parent modifiers remain visible to the linked source, including nested roll-ups. Execution resolves live targets when first polled, not when an unpolled operation is created. All inputs retain checked Context and allocation-domain requirements; cross-domain retention requires an explicit destination copy.
Matching and scalar relation statistics: with...Matching/without...Matching and field-statistic ...As methods accept unpurposed generated requests, QuerySelection or SelectQuery values. Matching embeds the bare query but retains complete filter metadata; its descriptor always comes from the declared relationship target. Field statistics materialize the selection before adding the aggregate, preserving the original fresh-selection options boundary. SQLite errors for unsupported statistical functions remain errors. Generated multi-step modifiers publish their complete operation metadata together after successful completion.
Relation analysis inputs: facetBy...As/AsWithOptions, groupBy...With/WithDetailsFrom, count...With, statsFrom.../As and reverse groupBy...WithDetails accept unpurposed generated requests, QuerySelection and SelectQuery values. Capture preserves complete selection metadata and snapshots without executing a child executor. Requests must share the checked Context binding; all inputs require the destination allocation domain or an explicit destination copy, including User-to-Global capture. Facet children need a nonblank comment at execution. Matching, roll-up and field-statistic methods retain separate conversion contracts.
Relation selection: `select...With(child)` accepts unpurposed requests from the same or another generated domain, or explicit QuerySelection/SelectQuery values. The runtime captures the materialized selection, including its options, without invoking a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Value inputs are kernel borrows and must remain alive through capture. Target-specific request overloads delegate to the same runtime capture and lifetime checks.
Child enhancement: `enhanceChild(child)` accepts an unpurposed request from the same or another generated domain, or explicit QuerySelection/SelectQuery values. It snapshots the complete selection and options without executing a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Ordinary wrapper captures preserve binding checks; explicit core values follow the kernel borrow contract.
Inheritance/query metadata: `matchTypes(types)` accepts Value spans and constrained input ranges, snapshots values into the bound Context and consumes single-pass ranges once. `withTypeGroup()`, `enhanceChild(request)`, `enhanceChildrenIfNeeded()` and `Q.productCategoriesWithChildren()`. The with-children entry clears slicing, includes self fields and descendants, and does not apply the default live-version filter.

Entity helpers: `ProductCategory::withId(user_context, id)` constructs a U64 Value in the explicit UserContext domain. `isLoaded(field)` reads scalar/relation availability; `setLoadState(state)` copies into the model's allocation domain and validates its indexed layout before replacement. An incompatible layout throws and preserves the old state; changing availability does not change field values or stage mutations.

Readonly runtime identity: `runtimeType()` reports the admitted next subtype or this model's static identity. A parent query still returns its declared C++ model; this hint does not select another repository, Checker or mutation owner. `Type` is validated before native fields and is omitted from ordinary dynamic properties and mutation values. Only the native view and its declared direct children are accepted; a deeper descendant is not a direct view. Missing/ordinary NULL retains no hint; wrong types and unknown names fail explicitly. JSON presentation retains an installed hint. Copies and shared-graph attachment preserve the loaded view; Context lifetime and explicit destination-copy requirements still apply.
General query: `withDeletedRows()`, `deletedRowsOnly()`, `appendSearchCriteria(expr)` and `filterProperty(left, FieldOperator, right)` preserve the source filter rules. `pageOffset(offset, size)`, `pageNumber(number, size)`, `pageDefault(number)`, `offsetOnly(offset)` and `top(size)` are available before/after purpose. Field `unselect...` methods preserve independent aliases; raw SQL methods follow the source explicit trusted-segment API and require application-controlled SQL.

Generic scalar criteria: the field's predicate prefix accepts `(FieldOperator, inputs)` where inputs is a range of values convertible to core Value. `create...Criteria(op, inputs)` is a const method on a bound request and returns `Ref<Expr>` in its allocation scope; append it with `appendSearchCriteria(criteria)` without another Context argument. Foreign UserContext IDs are rejected; use an explicit destination copy. Before/After and BetweenRange helpers retain source comparison and inclusive range semantics. These helpers are not generated for version, Boolean, object-reference or Business-ID fields where the original template omits them.

Scalar membership: source-supported `...In(inputs)` and `...NotIn(inputs)` accept input ranges whose elements convert to core Value, including arrays, vectors, spans and single-pass ranges. Values are copied into the bound request's allocator. Existing typed span overloads remain. The generic range overloads are omitted for Boolean, version, object-reference and Business-ID fields; Business-ID methods keep their distinct typed values. Neither route adds another Context argument.
Scalar comparisons: ordinary scalar Is/IsNot and non-ID ordered/Between methods also accept values constructible as core Value. Between can use independently typed lower/upper operands. Existing field-typed overloads remain, and the new overloads copy payloads into the bound allocator. Boolean/version/object-reference/Business-ID fields retain their separate contracts; unsupported values fail in constraints.
Text predicates: source-selected sound-like methods accept Value-constructible operands as well as text. Contains/start/end variants keep their text-only inputs. Generic sound-like overloads are omitted for large-text/password/Business-ID fields. Optional values are not implicitly converted to Value; use an explicit supported Value NULL or TypedNull when the intended criterion needs NULL. Numeric select...WithFunction helpers construct aggregate projections, and unselect removes the plain/raw field projection while preserving independent aliases and aggregates. SQLite rejects unsupported aggregate functions. SQLite rejects deferred GBK collation explicitly.
Current request state: `coreQuery()` returns an independent bare core snapshot; `query()` retains the integrated C++ representation. `queryOptions()` and `selection()` capture complete allocator-aware state. `std::move(request).intoQuery()` consumes the complete selection, applying options and child enhancements as in Rust 8.2.0. A consumed request rejects access. Destroy captured values before their Context closes, or explicitly deep-copy them into a destination scope; none of these operations extends Context lifetime or grants execution authority.
Relationship analysis: forward `groupBy...With(child)`, `groupBy...WithDetails()` and `groupBy...WithDetailsFrom(child)` use matching object queries. Forward/reverse `have...`, `haveNo...`, `with...Matching(child)` and `without...Matching(child)` preserve source membership semantics. Reverse collection `count...`, `count...As(alias)`, `count...With(alias, child)`, `statsFrom...As(alias, child)` and centrally named field aggregates attach results during executeForList/One/Page. executeForRows retains requested object grouping, relation aggregates, child enhancements and continuous aggregates through the shared row-enhancement runtime. Facets retain their separate execution contract.

Facet: `facetByRetailGroupAs(name, child)` defaults to all facets; `facetByRetailGroupAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Current aggregation: `groupBy`, `count`, `countAs`, typed field aggregates, `having`, `addAggregate` and selected-result ordering delegate to the shared runtime. SQLite implements the qualified standard-deviation, variance and bitwise kernels. Unsupported functions and deferred GBK collation fail explicitly. Read aggregate rows through `executeForRows(user_context)`; cache methods retain their source metadata and do not install an external cache integration.
Execution: `executeForCount(user_context)` returns an unsliced count; `executeForExists(user_context)` retains the query offset and limits to one compact row; `executeForFirst(user_context)` has the same first-or-empty contract as `executeForOne`. `executeForPage(user_context, offset, limit)` returns a typed list with total count. These methods require purpose and nonblank comment; only UserContext supplies runtime dependencies.

Typed JSON presentation: after `module(user_context).apply_to(user_context)`, decode with `user_context.decode_json_entity<ProductCategory>(value)` or `user_context.decode_json_entities<ProductCategory>(array)`. Both return Result and delegate to the shared installed-metadata runtime. Read back with `std::move(entity).into_json(user_context.memory_resource())`; nested loaded views preserve omitted fields, NULL and empty lists. Input cannot authorize a save or replace authoritative database loading. Persistent # fields and incoming runtime state are rejected.

Dynamic JSON: `filterWithJson(text)` applies model-aware self/foreign-key filters, dotted forward/reverse relation membership, `_orderBy`, `_start`, `_size`, `_pageSize` and `_page`. Read the [value and control rules](#dynamic-json-value-and-control-rules) before composing filters: array shape and first-element type select the operator, and unknown fields add no restriction.

Result adaptation: `returnType<Model>()` changes decoding and keeps the source query identity, projections and Context. `newEntity(user_context)` still creates ProductCategory. Result fields require appropriate projections/enhancements; adaptation does not load fields or issue SQL.

Current creation: `newEntity(user_context)` reserves a typed identity before constructing and binding the new model mutation state. Allocation failure propagates before construction. The source model retains its declared ID namespace and Context graph. Creation does not save or authorize persistence.
Fix provenance: where a model declares Context-root, Business-ID or clock fixes, Fix evidence identifies the canonical model independently of descriptor overrides. The generated Checker passes that same model identity to Business-ID allocation. Context-root assignments remain owned by trusted Context/Checker setup.

Request result markers: `returnType<T>()` accepts a non-Entity marker for request construction, inspection and composition without allocating a T. All execution methods, including compact rows/count/exists, and `newEntity(user_context)` require an Entity result. Restore an Entity marker before purpose/execution; source identity, Context binding and explicit destination-copy rules remain unchanged.

- Model: `id()`; Managed by the generated runtime. Changed `changedId()`; evaluation `evalId()`; expression `getId()`.
- Scalar predicates: `withIdIs`, `withIdIsNot`, `withIdGreaterThan`, `withIdGreaterThanOrEqualTo`, `withIdLessThan`, `withIdLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withIdBetween(lower, upper)`, `withIdIn(std::span<const std::uint64_t>)`, `withIdNotIn(std::span<const std::uint64_t>)`, `withIdIsNull()`, `withIdIsNotNull()`.
- Projection/order/group: `selectId()`, `orderByIdAsc()`, `orderByIdDesc()`, `groupById()`.
- Group/count: `groupById()`, `groupByIdAs(alias)`, `groupByIdWithFunction(alias, function)`, `countId()` and `countIdAs(alias)`.
- Scalar aggregate: `sumId()` uses alias `"sum_id"`; `sumIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgId()` uses alias `"avg_id"`; `avgIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minId()` uses alias `"min_id"`; `minIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxId()` uses alias `"max_id"`; `maxIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [product_category.id](assist/product_category/fields/id.md).

- Model: `retailGroupId()` / `updateRetailGroupId(const std::uint64_t&)`; changed `changedRetailGroupId()`; evaluation `evalRetailGroupId()`; expression `getRetailGroupId()`.
- Scalar predicates: `withRetailGroupIs`, `withRetailGroupIsNot`, `withRetailGroupGreaterThan`, `withRetailGroupGreaterThanOrEqualTo`, `withRetailGroupLessThan`, `withRetailGroupLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withRetailGroupBetween(lower, upper)`, `withRetailGroupIn(std::span<const std::uint64_t>)`, `withRetailGroupNotIn(std::span<const std::uint64_t>)`, `withRetailGroupIsNull()`, `withRetailGroupIsNotNull()`.
- Projection/order/group: `selectRetailGroupId()`, `orderByRetailGroupIdAsc()`, `orderByRetailGroupIdDesc()`, `groupByRetailGroup()`.
- Group/count: `groupByRetailGroup()`, `groupByRetailGroupAs(alias)`, `groupByRetailGroupWithFunction(alias, function)`, `countRetailGroup()` and `countRetailGroupAs(alias)`.
- Forward relation: `retailGroup()` returns const RetailGroup*, `updateRetailGroup(const RetailGroup&)`; query `selectRetailGroup()`, `selectRetailGroupWith(RetailGroupRequest<P>)`, `withRetailGroup(RetailGroupRequest<P>)`; expression `getRetailGroup()`.
Field Assist: [product_category.retail_group](assist/product_category/fields/retail_group.md).

- Model: `name()` / `updateName(std::string_view)`; changed `changedName()`; evaluation `evalName()`; expression `getName()`.
- Scalar predicates: `withNameIs`, `withNameIsNot`, `withNameGreaterThan`, `withNameGreaterThanOrEqualTo`, `withNameLessThan`, `withNameLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withNameBetween(lower, upper)`, `withNameIn(std::span<const String>)`, `withNameNotIn(std::span<const String>)`, `withNameIsNull()`, `withNameIsNotNull()`.
- Projection/order/group: `selectName()`, `orderByNameAsc()`, `orderByNameDesc()`, `groupByName()`.
- Group/count: `groupByName()`, `groupByNameAs(alias)`, `groupByNameWithFunction(alias, function)`, `countName()` and `countNameAs(alias)`.
- Scalar aggregate: `sumName()` uses alias `"sum_name"`; `sumNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgName()` uses alias `"avg_name"`; `avgNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minName()` uses alias `"min_name"`; `minNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxName()` uses alias `"max_name"`; `maxNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withNameContaining(text)`, `withNameStartingWith(text)`, `withNameEndingWith(text)`.
Field Assist: [product_category.name](assist/product_category/fields/name.md).

- Model: `categoryCode()` / `updateCategoryCode(std::string_view)`; changed `changedCategoryCode()`; evaluation `evalCategoryCode()`; expression `getCategoryCode()`.
- Scalar predicates: `withCategoryCodeIs`, `withCategoryCodeIsNot`, `withCategoryCodeGreaterThan`, `withCategoryCodeGreaterThanOrEqualTo`, `withCategoryCodeLessThan`, `withCategoryCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withCategoryCodeBetween(lower, upper)`, `withCategoryCodeIn(std::span<const String>)`, `withCategoryCodeNotIn(std::span<const String>)`, `withCategoryCodeIsNull()`, `withCategoryCodeIsNotNull()`.
- Projection/order/group: `selectCategoryCode()`, `orderByCategoryCodeAsc()`, `orderByCategoryCodeDesc()`, `groupByCategoryCode()`.
- Group/count: `groupByCategoryCode()`, `groupByCategoryCodeAs(alias)`, `groupByCategoryCodeWithFunction(alias, function)`, `countCategoryCode()` and `countCategoryCodeAs(alias)`.
- Scalar aggregate: `sumCategoryCode()` uses alias `"sum_category_code"`; `sumCategoryCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCategoryCode()` uses alias `"avg_category_code"`; `avgCategoryCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCategoryCode()` uses alias `"min_category_code"`; `minCategoryCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCategoryCode()` uses alias `"max_category_code"`; `maxCategoryCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withCategoryCodeContaining(text)`, `withCategoryCodeStartingWith(text)`, `withCategoryCodeEndingWith(text)`.
Field Assist: [product_category.category_code](assist/product_category/fields/category_code.md).

- Model: `createTime()`; Managed by the generated runtime. Changed `changedCreateTime()`; evaluation `evalCreateTime()`; expression `getCreateTime()`.
- Scalar predicates: `withCreateTimeIs`, `withCreateTimeIsNot`, `withCreateTimeGreaterThan`, `withCreateTimeGreaterThanOrEqualTo`, `withCreateTimeLessThan`, `withCreateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withCreateTimeBetween(lower, upper)`, `withCreateTimeIn(std::span<const Timestamp>)`, `withCreateTimeNotIn(std::span<const Timestamp>)`, `withCreateTimeIsNull()`, `withCreateTimeIsNotNull()`.
- Projection/order/group: `selectCreateTime()`, `orderByCreateTimeAsc()`, `orderByCreateTimeDesc()`, `groupByCreateTime()`.
- Group/count: `groupByCreateTime()`, `groupByCreateTimeAs(alias)`, `groupByCreateTimeWithFunction(alias, function)`, `countCreateTime()` and `countCreateTimeAs(alias)`.
- Scalar aggregate: `sumCreateTime()` uses alias `"sum_create_time"`; `sumCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreateTime()` uses alias `"avg_create_time"`; `avgCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreateTime()` uses alias `"min_create_time"`; `minCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreateTime()` uses alias `"max_create_time"`; `maxCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [product_category.create_time](assist/product_category/fields/create_time.md).

- Model: `updateTime()`; Managed by the generated runtime. Changed `changedUpdateTime()`; evaluation `evalUpdateTime()`; expression `getUpdateTime()`.
- Scalar predicates: `withUpdateTimeIs`, `withUpdateTimeIsNot`, `withUpdateTimeGreaterThan`, `withUpdateTimeGreaterThanOrEqualTo`, `withUpdateTimeLessThan`, `withUpdateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withUpdateTimeBetween(lower, upper)`, `withUpdateTimeIn(std::span<const Timestamp>)`, `withUpdateTimeNotIn(std::span<const Timestamp>)`, `withUpdateTimeIsNull()`, `withUpdateTimeIsNotNull()`.
- Projection/order/group: `selectUpdateTime()`, `orderByUpdateTimeAsc()`, `orderByUpdateTimeDesc()`, `groupByUpdateTime()`.
- Group/count: `groupByUpdateTime()`, `groupByUpdateTimeAs(alias)`, `groupByUpdateTimeWithFunction(alias, function)`, `countUpdateTime()` and `countUpdateTimeAs(alias)`.
- Scalar aggregate: `sumUpdateTime()` uses alias `"sum_update_time"`; `sumUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUpdateTime()` uses alias `"avg_update_time"`; `avgUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUpdateTime()` uses alias `"min_update_time"`; `minUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUpdateTime()` uses alias `"max_update_time"`; `maxUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [product_category.update_time](assist/product_category/fields/update_time.md).

- Model: `version()`; Managed by the generated runtime. Changed `changedVersion()`; evaluation `evalVersion()`; expression `getVersion()`.
- Scalar predicates: `withVersionIs`, `withVersionIsNot`, `withVersionGreaterThan`, `withVersionGreaterThanOrEqualTo`, `withVersionLessThan`, `withVersionLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withVersionBetween(lower, upper)`, `withVersionIn(std::span<const std::int64_t>)`, `withVersionNotIn(std::span<const std::int64_t>)`, `withVersionIsNull()`, `withVersionIsNotNull()`.
- Projection/order/group: `selectVersion()`, `orderByVersionAsc()`, `orderByVersionDesc()`, `groupByVersion()`.
- Group/count: `groupByVersion()`, `groupByVersionAs(alias)`, `groupByVersionWithFunction(alias, function)`, `countVersion()` and `countVersionAs(alias)`.
- Scalar aggregate: `sumVersion()` uses alias `"sum_version"`; `sumVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgVersion()` uses alias `"avg_version"`; `avgVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minVersion()` uses alias `"min_version"`; `minVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxVersion()` uses alias `"max_version"`; `maxVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [product_category.version](assist/product_category/fields/version.md).

- Model relation evaluation: `evalRetailGroup()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalStockItemList()`; query view handle: `stockItemListHandle()`.
- Reverse relation: `stockItemList()` returns SmartList<StockItem>&; query `selectStockItemList()`, `selectStockItemListWith(StockItemRequest<P>)`, `withStockItemList(StockItemRequest<P>)`; expression `getStockItemList()`.
Field Assist: [product_category.stock_item_list](assist/product_category/fields/stock_item_list.md).

## StockItem
Progressive workflows: [Write](assist/stock_item/write.md), [Query](assist/stock_item/query.md), [List page](assist/stock_item/list_page.md), [Stream](assist/stock_item/stream.md), [E reads](assist/stock_item/expression.md).

Entries: `Q.stockItems()` and `Q.stockItemsMinimal()`. Evaluation: `E::stockItem(entity)`.

Live roll-up: `source.rollUpTo...()` creates and returns the declared parent request; `source.rollUpTo...With(parent)` returns that parent's result type. Both source and parent must be unpurposed. Pass `std::move(parent)` to transfer its live publication identity; an ordinary value copy freezes its current selection. QuerySelection, SelectQuery and requests for a different model are not roll-up inputs. Later parent modifiers remain visible to the linked source, including nested roll-ups. Execution resolves live targets when first polled, not when an unpolled operation is created. All inputs retain checked Context and allocation-domain requirements; cross-domain retention requires an explicit destination copy.
Matching and scalar relation statistics: with...Matching/without...Matching and field-statistic ...As methods accept unpurposed generated requests, QuerySelection or SelectQuery values. Matching embeds the bare query but retains complete filter metadata; its descriptor always comes from the declared relationship target. Field statistics materialize the selection before adding the aggregate, preserving the original fresh-selection options boundary. SQLite errors for unsupported statistical functions remain errors. Generated multi-step modifiers publish their complete operation metadata together after successful completion.
Relation analysis inputs: facetBy...As/AsWithOptions, groupBy...With/WithDetailsFrom, count...With, statsFrom.../As and reverse groupBy...WithDetails accept unpurposed generated requests, QuerySelection and SelectQuery values. Capture preserves complete selection metadata and snapshots without executing a child executor. Requests must share the checked Context binding; all inputs require the destination allocation domain or an explicit destination copy, including User-to-Global capture. Facet children need a nonblank comment at execution. Matching, roll-up and field-statistic methods retain separate conversion contracts.
Relation selection: `select...With(child)` accepts unpurposed requests from the same or another generated domain, or explicit QuerySelection/SelectQuery values. The runtime captures the materialized selection, including its options, without invoking a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Value inputs are kernel borrows and must remain alive through capture. Target-specific request overloads delegate to the same runtime capture and lifetime checks.
Child enhancement: `enhanceChild(child)` accepts an unpurposed request from the same or another generated domain, or explicit QuerySelection/SelectQuery values. It snapshots the complete selection and options without executing a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Ordinary wrapper captures preserve binding checks; explicit core values follow the kernel borrow contract.
Inheritance/query metadata: `matchTypes(types)` accepts Value spans and constrained input ranges, snapshots values into the bound Context and consumes single-pass ranges once. `withTypeGroup()`, `enhanceChild(request)`, `enhanceChildrenIfNeeded()` and `Q.stockItemsWithChildren()`. The with-children entry clears slicing, includes self fields and descendants, and does not apply the default live-version filter.

Entity helpers: `StockItem::withId(user_context, id)` constructs a U64 Value in the explicit UserContext domain. `isLoaded(field)` reads scalar/relation availability; `setLoadState(state)` copies into the model's allocation domain and validates its indexed layout before replacement. An incompatible layout throws and preserves the old state; changing availability does not change field values or stage mutations.

Readonly runtime identity: `runtimeType()` reports the admitted next subtype or this model's static identity. A parent query still returns its declared C++ model; this hint does not select another repository, Checker or mutation owner. `Type` is validated before native fields and is omitted from ordinary dynamic properties and mutation values. Only the native view and its declared direct children are accepted; a deeper descendant is not a direct view. Missing/ordinary NULL retains no hint; wrong types and unknown names fail explicitly. JSON presentation retains an installed hint. Copies and shared-graph attachment preserve the loaded view; Context lifetime and explicit destination-copy requirements still apply.
General query: `withDeletedRows()`, `deletedRowsOnly()`, `appendSearchCriteria(expr)` and `filterProperty(left, FieldOperator, right)` preserve the source filter rules. `pageOffset(offset, size)`, `pageNumber(number, size)`, `pageDefault(number)`, `offsetOnly(offset)` and `top(size)` are available before/after purpose. Field `unselect...` methods preserve independent aliases; raw SQL methods follow the source explicit trusted-segment API and require application-controlled SQL.

Generic scalar criteria: the field's predicate prefix accepts `(FieldOperator, inputs)` where inputs is a range of values convertible to core Value. `create...Criteria(op, inputs)` is a const method on a bound request and returns `Ref<Expr>` in its allocation scope; append it with `appendSearchCriteria(criteria)` without another Context argument. Foreign UserContext IDs are rejected; use an explicit destination copy. Before/After and BetweenRange helpers retain source comparison and inclusive range semantics. These helpers are not generated for version, Boolean, object-reference or Business-ID fields where the original template omits them.

Scalar membership: source-supported `...In(inputs)` and `...NotIn(inputs)` accept input ranges whose elements convert to core Value, including arrays, vectors, spans and single-pass ranges. Values are copied into the bound request's allocator. Existing typed span overloads remain. The generic range overloads are omitted for Boolean, version, object-reference and Business-ID fields; Business-ID methods keep their distinct typed values. Neither route adds another Context argument.
Scalar comparisons: ordinary scalar Is/IsNot and non-ID ordered/Between methods also accept values constructible as core Value. Between can use independently typed lower/upper operands. Existing field-typed overloads remain, and the new overloads copy payloads into the bound allocator. Boolean/version/object-reference/Business-ID fields retain their separate contracts; unsupported values fail in constraints.
Text predicates: source-selected sound-like methods accept Value-constructible operands as well as text. Contains/start/end variants keep their text-only inputs. Generic sound-like overloads are omitted for large-text/password/Business-ID fields. Optional values are not implicitly converted to Value; use an explicit supported Value NULL or TypedNull when the intended criterion needs NULL. Numeric select...WithFunction helpers construct aggregate projections, and unselect removes the plain/raw field projection while preserving independent aliases and aggregates. SQLite rejects unsupported aggregate functions. SQLite rejects deferred GBK collation explicitly.
Current request state: `coreQuery()` returns an independent bare core snapshot; `query()` retains the integrated C++ representation. `queryOptions()` and `selection()` capture complete allocator-aware state. `std::move(request).intoQuery()` consumes the complete selection, applying options and child enhancements as in Rust 8.2.0. A consumed request rejects access. Destroy captured values before their Context closes, or explicitly deep-copy them into a destination scope; none of these operations extends Context lifetime or grants execution authority.
Relationship analysis: forward `groupBy...With(child)`, `groupBy...WithDetails()` and `groupBy...WithDetailsFrom(child)` use matching object queries. Forward/reverse `have...`, `haveNo...`, `with...Matching(child)` and `without...Matching(child)` preserve source membership semantics. Reverse collection `count...`, `count...As(alias)`, `count...With(alias, child)`, `statsFrom...As(alias, child)` and centrally named field aggregates attach results during executeForList/One/Page. executeForRows retains requested object grouping, relation aggregates, child enhancements and continuous aggregates through the shared row-enhancement runtime. Facets retain their separate execution contract.

Facet: `facetByProductCategoryAs(name, child)` defaults to all facets; `facetByProductCategoryAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Current aggregation: `groupBy`, `count`, `countAs`, typed field aggregates, `having`, `addAggregate` and selected-result ordering delegate to the shared runtime. SQLite implements the qualified standard-deviation, variance and bitwise kernels. Unsupported functions and deferred GBK collation fail explicitly. Read aggregate rows through `executeForRows(user_context)`; cache methods retain their source metadata and do not install an external cache integration.
Execution: `executeForCount(user_context)` returns an unsliced count; `executeForExists(user_context)` retains the query offset and limits to one compact row; `executeForFirst(user_context)` has the same first-or-empty contract as `executeForOne`. `executeForPage(user_context, offset, limit)` returns a typed list with total count. These methods require purpose and nonblank comment; only UserContext supplies runtime dependencies.

Typed JSON presentation: after `module(user_context).apply_to(user_context)`, decode with `user_context.decode_json_entity<StockItem>(value)` or `user_context.decode_json_entities<StockItem>(array)`. Both return Result and delegate to the shared installed-metadata runtime. Read back with `std::move(entity).into_json(user_context.memory_resource())`; nested loaded views preserve omitted fields, NULL and empty lists. Input cannot authorize a save or replace authoritative database loading. Persistent # fields and incoming runtime state are rejected.

Dynamic JSON: `filterWithJson(text)` applies model-aware self/foreign-key filters, dotted forward/reverse relation membership, `_orderBy`, `_start`, `_size`, `_pageSize` and `_page`. Read the [value and control rules](#dynamic-json-value-and-control-rules) before composing filters: array shape and first-element type select the operator, and unknown fields add no restriction.

Result adaptation: `returnType<Model>()` changes decoding and keeps the source query identity, projections and Context. `newEntity(user_context)` still creates StockItem. Result fields require appropriate projections/enhancements; adaptation does not load fields or issue SQL.

Current creation: `newEntity(user_context)` reserves a typed identity before constructing and binding the new model mutation state. Allocation failure propagates before construction. The source model retains its declared ID namespace and Context graph. Creation does not save or authorize persistence.
Fix provenance: where a model declares Context-root, Business-ID or clock fixes, Fix evidence identifies the canonical model independently of descriptor overrides. The generated Checker passes that same model identity to Business-ID allocation. Context-root assignments remain owned by trusted Context/Checker setup.

Request result markers: `returnType<T>()` accepts a non-Entity marker for request construction, inspection and composition without allocating a T. All execution methods, including compact rows/count/exists, and `newEntity(user_context)` require an Entity result. Restore an Entity marker before purpose/execution; source identity, Context binding and explicit destination-copy rules remain unchanged.

- Model: `id()`; Managed by the generated runtime. Changed `changedId()`; evaluation `evalId()`; expression `getId()`.
- Scalar predicates: `withIdIs`, `withIdIsNot`, `withIdGreaterThan`, `withIdGreaterThanOrEqualTo`, `withIdLessThan`, `withIdLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withIdBetween(lower, upper)`, `withIdIn(std::span<const std::uint64_t>)`, `withIdNotIn(std::span<const std::uint64_t>)`, `withIdIsNull()`, `withIdIsNotNull()`.
- Projection/order/group: `selectId()`, `orderByIdAsc()`, `orderByIdDesc()`, `groupById()`.
- Group/count: `groupById()`, `groupByIdAs(alias)`, `groupByIdWithFunction(alias, function)`, `countId()` and `countIdAs(alias)`.
- Scalar aggregate: `sumId()` uses alias `"sum_id"`; `sumIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgId()` uses alias `"avg_id"`; `avgIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minId()` uses alias `"min_id"`; `minIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxId()` uses alias `"max_id"`; `maxIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [stock_item.id](assist/stock_item/fields/id.md).

- Model: `productCategoryId()` / `updateProductCategoryId(const std::uint64_t&)`; changed `changedProductCategoryId()`; evaluation `evalProductCategoryId()`; expression `getProductCategoryId()`.
- Scalar predicates: `withProductCategoryIs`, `withProductCategoryIsNot`, `withProductCategoryGreaterThan`, `withProductCategoryGreaterThanOrEqualTo`, `withProductCategoryLessThan`, `withProductCategoryLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withProductCategoryBetween(lower, upper)`, `withProductCategoryIn(std::span<const std::uint64_t>)`, `withProductCategoryNotIn(std::span<const std::uint64_t>)`, `withProductCategoryIsNull()`, `withProductCategoryIsNotNull()`.
- Projection/order/group: `selectProductCategoryId()`, `orderByProductCategoryIdAsc()`, `orderByProductCategoryIdDesc()`, `groupByProductCategory()`.
- Group/count: `groupByProductCategory()`, `groupByProductCategoryAs(alias)`, `groupByProductCategoryWithFunction(alias, function)`, `countProductCategory()` and `countProductCategoryAs(alias)`.
- Forward relation: `productCategory()` returns const ProductCategory*, `updateProductCategory(const ProductCategory&)`; query `selectProductCategory()`, `selectProductCategoryWith(ProductCategoryRequest<P>)`, `withProductCategory(ProductCategoryRequest<P>)`; expression `getProductCategory()`.
Field Assist: [stock_item.product_category](assist/stock_item/fields/product_category.md).

- Model: `skuCode()` / `updateSkuCode(std::string_view)`; changed `changedSkuCode()`; evaluation `evalSkuCode()`; expression `getSkuCode()`.
- Scalar predicates: `withSkuCodeIs`, `withSkuCodeIsNot`, `withSkuCodeGreaterThan`, `withSkuCodeGreaterThanOrEqualTo`, `withSkuCodeLessThan`, `withSkuCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withSkuCodeBetween(lower, upper)`, `withSkuCodeIn(std::span<const String>)`, `withSkuCodeNotIn(std::span<const String>)`, `withSkuCodeIsNull()`, `withSkuCodeIsNotNull()`.
- Projection/order/group: `selectSkuCode()`, `orderBySkuCodeAsc()`, `orderBySkuCodeDesc()`, `groupBySkuCode()`.
- Group/count: `groupBySkuCode()`, `groupBySkuCodeAs(alias)`, `groupBySkuCodeWithFunction(alias, function)`, `countSkuCode()` and `countSkuCodeAs(alias)`.
- Scalar aggregate: `sumSkuCode()` uses alias `"sum_sku_code"`; `sumSkuCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgSkuCode()` uses alias `"avg_sku_code"`; `avgSkuCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minSkuCode()` uses alias `"min_sku_code"`; `minSkuCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxSkuCode()` uses alias `"max_sku_code"`; `maxSkuCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withSkuCodeContaining(text)`, `withSkuCodeStartingWith(text)`, `withSkuCodeEndingWith(text)`.
Field Assist: [stock_item.sku_code](assist/stock_item/fields/sku_code.md).

- Model: `name()` / `updateName(std::string_view)`; changed `changedName()`; evaluation `evalName()`; expression `getName()`.
- Scalar predicates: `withNameIs`, `withNameIsNot`, `withNameGreaterThan`, `withNameGreaterThanOrEqualTo`, `withNameLessThan`, `withNameLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withNameBetween(lower, upper)`, `withNameIn(std::span<const String>)`, `withNameNotIn(std::span<const String>)`, `withNameIsNull()`, `withNameIsNotNull()`.
- Projection/order/group: `selectName()`, `orderByNameAsc()`, `orderByNameDesc()`, `groupByName()`.
- Group/count: `groupByName()`, `groupByNameAs(alias)`, `groupByNameWithFunction(alias, function)`, `countName()` and `countNameAs(alias)`.
- Scalar aggregate: `sumName()` uses alias `"sum_name"`; `sumNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgName()` uses alias `"avg_name"`; `avgNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minName()` uses alias `"min_name"`; `minNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxName()` uses alias `"max_name"`; `maxNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withNameContaining(text)`, `withNameStartingWith(text)`, `withNameEndingWith(text)`.
Field Assist: [stock_item.name](assist/stock_item/fields/name.md).

- Model: `createTime()`; Managed by the generated runtime. Changed `changedCreateTime()`; evaluation `evalCreateTime()`; expression `getCreateTime()`.
- Scalar predicates: `withCreateTimeIs`, `withCreateTimeIsNot`, `withCreateTimeGreaterThan`, `withCreateTimeGreaterThanOrEqualTo`, `withCreateTimeLessThan`, `withCreateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withCreateTimeBetween(lower, upper)`, `withCreateTimeIn(std::span<const Timestamp>)`, `withCreateTimeNotIn(std::span<const Timestamp>)`, `withCreateTimeIsNull()`, `withCreateTimeIsNotNull()`.
- Projection/order/group: `selectCreateTime()`, `orderByCreateTimeAsc()`, `orderByCreateTimeDesc()`, `groupByCreateTime()`.
- Group/count: `groupByCreateTime()`, `groupByCreateTimeAs(alias)`, `groupByCreateTimeWithFunction(alias, function)`, `countCreateTime()` and `countCreateTimeAs(alias)`.
- Scalar aggregate: `sumCreateTime()` uses alias `"sum_create_time"`; `sumCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreateTime()` uses alias `"avg_create_time"`; `avgCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreateTime()` uses alias `"min_create_time"`; `minCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreateTime()` uses alias `"max_create_time"`; `maxCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [stock_item.create_time](assist/stock_item/fields/create_time.md).

- Model: `updateTime()`; Managed by the generated runtime. Changed `changedUpdateTime()`; evaluation `evalUpdateTime()`; expression `getUpdateTime()`.
- Scalar predicates: `withUpdateTimeIs`, `withUpdateTimeIsNot`, `withUpdateTimeGreaterThan`, `withUpdateTimeGreaterThanOrEqualTo`, `withUpdateTimeLessThan`, `withUpdateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withUpdateTimeBetween(lower, upper)`, `withUpdateTimeIn(std::span<const Timestamp>)`, `withUpdateTimeNotIn(std::span<const Timestamp>)`, `withUpdateTimeIsNull()`, `withUpdateTimeIsNotNull()`.
- Projection/order/group: `selectUpdateTime()`, `orderByUpdateTimeAsc()`, `orderByUpdateTimeDesc()`, `groupByUpdateTime()`.
- Group/count: `groupByUpdateTime()`, `groupByUpdateTimeAs(alias)`, `groupByUpdateTimeWithFunction(alias, function)`, `countUpdateTime()` and `countUpdateTimeAs(alias)`.
- Scalar aggregate: `sumUpdateTime()` uses alias `"sum_update_time"`; `sumUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUpdateTime()` uses alias `"avg_update_time"`; `avgUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUpdateTime()` uses alias `"min_update_time"`; `minUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUpdateTime()` uses alias `"max_update_time"`; `maxUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [stock_item.update_time](assist/stock_item/fields/update_time.md).

- Model: `version()`; Managed by the generated runtime. Changed `changedVersion()`; evaluation `evalVersion()`; expression `getVersion()`.
- Scalar predicates: `withVersionIs`, `withVersionIsNot`, `withVersionGreaterThan`, `withVersionGreaterThanOrEqualTo`, `withVersionLessThan`, `withVersionLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withVersionBetween(lower, upper)`, `withVersionIn(std::span<const std::int64_t>)`, `withVersionNotIn(std::span<const std::int64_t>)`, `withVersionIsNull()`, `withVersionIsNotNull()`.
- Projection/order/group: `selectVersion()`, `orderByVersionAsc()`, `orderByVersionDesc()`, `groupByVersion()`.
- Group/count: `groupByVersion()`, `groupByVersionAs(alias)`, `groupByVersionWithFunction(alias, function)`, `countVersion()` and `countVersionAs(alias)`.
- Scalar aggregate: `sumVersion()` uses alias `"sum_version"`; `sumVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgVersion()` uses alias `"avg_version"`; `avgVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minVersion()` uses alias `"min_version"`; `minVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxVersion()` uses alias `"max_version"`; `maxVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [stock_item.version](assist/stock_item/fields/version.md).

- Model relation evaluation: `evalProductCategory()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalSalesLineList()`; query view handle: `salesLineListHandle()`.
- Reverse relation: `salesLineList()` returns SmartList<SalesLine>&; query `selectSalesLineList()`, `selectSalesLineListWith(SalesLineRequest<P>)`, `withSalesLineList(SalesLineRequest<P>)`; expression `getSalesLineList()`.
Field Assist: [stock_item.sales_line_list](assist/stock_item/fields/sales_line_list.md).

## SalesChannel
Progressive workflows: [Write](assist/sales_channel/write.md), [Query](assist/sales_channel/query.md), [List page](assist/sales_channel/list_page.md), [Stream](assist/sales_channel/stream.md), [E reads](assist/sales_channel/expression.md).

Entries: `Q.salesChannels()` and `Q.salesChannelsMinimal()`. Evaluation: `E::salesChannel(entity)`.

Live roll-up: `source.rollUpTo...()` creates and returns the declared parent request; `source.rollUpTo...With(parent)` returns that parent's result type. Both source and parent must be unpurposed. Pass `std::move(parent)` to transfer its live publication identity; an ordinary value copy freezes its current selection. QuerySelection, SelectQuery and requests for a different model are not roll-up inputs. Later parent modifiers remain visible to the linked source, including nested roll-ups. Execution resolves live targets when first polled, not when an unpolled operation is created. All inputs retain checked Context and allocation-domain requirements; cross-domain retention requires an explicit destination copy.
Matching and scalar relation statistics: with...Matching/without...Matching and field-statistic ...As methods accept unpurposed generated requests, QuerySelection or SelectQuery values. Matching embeds the bare query but retains complete filter metadata; its descriptor always comes from the declared relationship target. Field statistics materialize the selection before adding the aggregate, preserving the original fresh-selection options boundary. SQLite errors for unsupported statistical functions remain errors. Generated multi-step modifiers publish their complete operation metadata together after successful completion.
Relation analysis inputs: facetBy...As/AsWithOptions, groupBy...With/WithDetailsFrom, count...With, statsFrom.../As and reverse groupBy...WithDetails accept unpurposed generated requests, QuerySelection and SelectQuery values. Capture preserves complete selection metadata and snapshots without executing a child executor. Requests must share the checked Context binding; all inputs require the destination allocation domain or an explicit destination copy, including User-to-Global capture. Facet children need a nonblank comment at execution. Matching, roll-up and field-statistic methods retain separate conversion contracts.
Relation selection: `select...With(child)` accepts unpurposed requests from the same or another generated domain, or explicit QuerySelection/SelectQuery values. The runtime captures the materialized selection, including its options, without invoking a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Value inputs are kernel borrows and must remain alive through capture. Target-specific request overloads delegate to the same runtime capture and lifetime checks.
Child enhancement: `enhanceChild(child)` accepts an unpurposed request from the same or another generated domain, or explicit QuerySelection/SelectQuery values. It snapshots the complete selection and options without executing a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Ordinary wrapper captures preserve binding checks; explicit core values follow the kernel borrow contract.
Inheritance/query metadata: `matchTypes(types)` accepts Value spans and constrained input ranges, snapshots values into the bound Context and consumes single-pass ranges once. `withTypeGroup()`, `enhanceChild(request)`, `enhanceChildrenIfNeeded()` and `Q.salesChannelsWithChildren()`. The with-children entry clears slicing, includes self fields and descendants, and does not apply the default live-version filter.

Entity helpers: `SalesChannel::withId(user_context, id)` constructs a U64 Value in the explicit UserContext domain. `isLoaded(field)` reads scalar/relation availability; `setLoadState(state)` copies into the model's allocation domain and validates its indexed layout before replacement. An incompatible layout throws and preserves the old state; changing availability does not change field values or stage mutations.

Readonly runtime identity: `runtimeType()` reports the admitted next subtype or this model's static identity. A parent query still returns its declared C++ model; this hint does not select another repository, Checker or mutation owner. `Type` is validated before native fields and is omitted from ordinary dynamic properties and mutation values. Only the native view and its declared direct children are accepted; a deeper descendant is not a direct view. Missing/ordinary NULL retains no hint; wrong types and unknown names fail explicitly. JSON presentation retains an installed hint. Copies and shared-graph attachment preserve the loaded view; Context lifetime and explicit destination-copy requirements still apply.
General query: `withDeletedRows()`, `deletedRowsOnly()`, `appendSearchCriteria(expr)` and `filterProperty(left, FieldOperator, right)` preserve the source filter rules. `pageOffset(offset, size)`, `pageNumber(number, size)`, `pageDefault(number)`, `offsetOnly(offset)` and `top(size)` are available before/after purpose. Field `unselect...` methods preserve independent aliases; raw SQL methods follow the source explicit trusted-segment API and require application-controlled SQL.

Generic scalar criteria: the field's predicate prefix accepts `(FieldOperator, inputs)` where inputs is a range of values convertible to core Value. `create...Criteria(op, inputs)` is a const method on a bound request and returns `Ref<Expr>` in its allocation scope; append it with `appendSearchCriteria(criteria)` without another Context argument. Foreign UserContext IDs are rejected; use an explicit destination copy. Before/After and BetweenRange helpers retain source comparison and inclusive range semantics. These helpers are not generated for version, Boolean, object-reference or Business-ID fields where the original template omits them.

Scalar membership: source-supported `...In(inputs)` and `...NotIn(inputs)` accept input ranges whose elements convert to core Value, including arrays, vectors, spans and single-pass ranges. Values are copied into the bound request's allocator. Existing typed span overloads remain. The generic range overloads are omitted for Boolean, version, object-reference and Business-ID fields; Business-ID methods keep their distinct typed values. Neither route adds another Context argument.
Scalar comparisons: ordinary scalar Is/IsNot and non-ID ordered/Between methods also accept values constructible as core Value. Between can use independently typed lower/upper operands. Existing field-typed overloads remain, and the new overloads copy payloads into the bound allocator. Boolean/version/object-reference/Business-ID fields retain their separate contracts; unsupported values fail in constraints.
Text predicates: source-selected sound-like methods accept Value-constructible operands as well as text. Contains/start/end variants keep their text-only inputs. Generic sound-like overloads are omitted for large-text/password/Business-ID fields. Optional values are not implicitly converted to Value; use an explicit supported Value NULL or TypedNull when the intended criterion needs NULL. Numeric select...WithFunction helpers construct aggregate projections, and unselect removes the plain/raw field projection while preserving independent aliases and aggregates. SQLite rejects unsupported aggregate functions. SQLite rejects deferred GBK collation explicitly.
Current request state: `coreQuery()` returns an independent bare core snapshot; `query()` retains the integrated C++ representation. `queryOptions()` and `selection()` capture complete allocator-aware state. `std::move(request).intoQuery()` consumes the complete selection, applying options and child enhancements as in Rust 8.2.0. A consumed request rejects access. Destroy captured values before their Context closes, or explicitly deep-copy them into a destination scope; none of these operations extends Context lifetime or grants execution authority.
Relationship analysis: forward `groupBy...With(child)`, `groupBy...WithDetails()` and `groupBy...WithDetailsFrom(child)` use matching object queries. Forward/reverse `have...`, `haveNo...`, `with...Matching(child)` and `without...Matching(child)` preserve source membership semantics. Reverse collection `count...`, `count...As(alias)`, `count...With(alias, child)`, `statsFrom...As(alias, child)` and centrally named field aggregates attach results during executeForList/One/Page. executeForRows retains requested object grouping, relation aggregates, child enhancements and continuous aggregates through the shared row-enhancement runtime. Facets retain their separate execution contract.

Facet: `facetByRetailGroupAs(name, child)` defaults to all facets; `facetByRetailGroupAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Current aggregation: `groupBy`, `count`, `countAs`, typed field aggregates, `having`, `addAggregate` and selected-result ordering delegate to the shared runtime. SQLite implements the qualified standard-deviation, variance and bitwise kernels. Unsupported functions and deferred GBK collation fail explicitly. Read aggregate rows through `executeForRows(user_context)`; cache methods retain their source metadata and do not install an external cache integration.
Execution: `executeForCount(user_context)` returns an unsliced count; `executeForExists(user_context)` retains the query offset and limits to one compact row; `executeForFirst(user_context)` has the same first-or-empty contract as `executeForOne`. `executeForPage(user_context, offset, limit)` returns a typed list with total count. These methods require purpose and nonblank comment; only UserContext supplies runtime dependencies.

Typed JSON presentation: after `module(user_context).apply_to(user_context)`, decode with `user_context.decode_json_entity<SalesChannel>(value)` or `user_context.decode_json_entities<SalesChannel>(array)`. Both return Result and delegate to the shared installed-metadata runtime. Read back with `std::move(entity).into_json(user_context.memory_resource())`; nested loaded views preserve omitted fields, NULL and empty lists. Input cannot authorize a save or replace authoritative database loading. Persistent # fields and incoming runtime state are rejected.

Dynamic JSON: `filterWithJson(text)` applies model-aware self/foreign-key filters, dotted forward/reverse relation membership, `_orderBy`, `_start`, `_size`, `_pageSize` and `_page`. Read the [value and control rules](#dynamic-json-value-and-control-rules) before composing filters: array shape and first-element type select the operator, and unknown fields add no restriction.

Result adaptation: `returnType<Model>()` changes decoding and keeps the source query identity, projections and Context. `newEntity(user_context)` still creates SalesChannel. Result fields require appropriate projections/enhancements; adaptation does not load fields or issue SQL.

Current creation: `newEntity(user_context)` reserves a typed identity before constructing and binding the new model mutation state. Allocation failure propagates before construction. The source model retains its declared ID namespace and Context graph. Creation does not save or authorize persistence.
Fix provenance: where a model declares Context-root, Business-ID or clock fixes, Fix evidence identifies the canonical model independently of descriptor overrides. The generated Checker passes that same model identity to Business-ID allocation. Context-root assignments remain owned by trusted Context/Checker setup.

Request result markers: `returnType<T>()` accepts a non-Entity marker for request construction, inspection and composition without allocating a T. All execution methods, including compact rows/count/exists, and `newEntity(user_context)` require an Entity result. Restore an Entity marker before purpose/execution; source identity, Context binding and explicit destination-copy rules remain unchanged.

- Model: `retailGroupId()`; Managed by model seed reconciliation. Changed `changedRetailGroupId()`; evaluation `evalRetailGroupId()`; expression `getRetailGroupId()`.
- Scalar predicates: `withRetailGroupIs`, `withRetailGroupIsNot`, `withRetailGroupGreaterThan`, `withRetailGroupGreaterThanOrEqualTo`, `withRetailGroupLessThan`, `withRetailGroupLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withRetailGroupBetween(lower, upper)`, `withRetailGroupIn(std::span<const std::uint64_t>)`, `withRetailGroupNotIn(std::span<const std::uint64_t>)`, `withRetailGroupIsNull()`, `withRetailGroupIsNotNull()`.
- Projection/order/group: `selectRetailGroupId()`, `orderByRetailGroupIdAsc()`, `orderByRetailGroupIdDesc()`, `groupByRetailGroup()`.
- Group/count: `groupByRetailGroup()`, `groupByRetailGroupAs(alias)`, `groupByRetailGroupWithFunction(alias, function)`, `countRetailGroup()` and `countRetailGroupAs(alias)`.
- Forward relation: `retailGroup()` returns const RetailGroup*, `updateRetailGroup(const RetailGroup&)`; query `selectRetailGroup()`, `selectRetailGroupWith(RetailGroupRequest<P>)`, `withRetailGroup(RetailGroupRequest<P>)`; expression `getRetailGroup()`.
Field Assist: [sales_channel.retail_group](assist/sales_channel/fields/retail_group.md).

- Model: `id()`; Managed by model seed reconciliation. Changed `changedId()`; evaluation `evalId()`; expression `getId()`.
- Candidate filters: `withIdIsValue1001()` and `withIdIsNotValue1001()`; exact value `1001`.
- Candidate filters: `withIdIsValue1002()` and `withIdIsNotValue1002()`; exact value `1002`.
- Scalar predicates: `withIdIs`, `withIdIsNot`, `withIdGreaterThan`, `withIdGreaterThanOrEqualTo`, `withIdLessThan`, `withIdLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withIdBetween(lower, upper)`, `withIdIn(std::span<const std::uint64_t>)`, `withIdNotIn(std::span<const std::uint64_t>)`, `withIdIsNull()`, `withIdIsNotNull()`.
- Projection/order/group: `selectId()`, `orderByIdAsc()`, `orderByIdDesc()`, `groupById()`.
- Group/count: `groupById()`, `groupByIdAs(alias)`, `groupByIdWithFunction(alias, function)`, `countId()` and `countIdAs(alias)`.
- Scalar aggregate: `sumId()` uses alias `"sum_id"`; `sumIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgId()` uses alias `"avg_id"`; `avgIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minId()` uses alias `"min_id"`; `minIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxId()` uses alias `"max_id"`; `maxIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_channel.id](assist/sales_channel/fields/id.md).

- Model: `name()`; Managed by model seed reconciliation. Changed `changedName()`; evaluation `evalName()`; expression `getName()`.
- Candidate filters: `withNameIsOnline()` and `withNameIsNotOnline()`; exact value `Online`.
- Candidate filters: `withNameIsCounter()` and `withNameIsNotCounter()`; exact value `Counter`.
- Scalar predicates: `withNameIs`, `withNameIsNot`, `withNameGreaterThan`, `withNameGreaterThanOrEqualTo`, `withNameLessThan`, `withNameLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withNameBetween(lower, upper)`, `withNameIn(std::span<const String>)`, `withNameNotIn(std::span<const String>)`, `withNameIsNull()`, `withNameIsNotNull()`.
- Projection/order/group: `selectName()`, `orderByNameAsc()`, `orderByNameDesc()`, `groupByName()`.
- Group/count: `groupByName()`, `groupByNameAs(alias)`, `groupByNameWithFunction(alias, function)`, `countName()` and `countNameAs(alias)`.
- Scalar aggregate: `sumName()` uses alias `"sum_name"`; `sumNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgName()` uses alias `"avg_name"`; `avgNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minName()` uses alias `"min_name"`; `minNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxName()` uses alias `"max_name"`; `maxNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withNameContaining(text)`, `withNameStartingWith(text)`, `withNameEndingWith(text)`.
Field Assist: [sales_channel.name](assist/sales_channel/fields/name.md).

- Model: `code()`; Managed by model seed reconciliation. Changed `changedCode()`; evaluation `evalCode()`; expression `getCode()`.
- Candidate filters: `withCodeIsOnlinE()` and `withCodeIsNotOnlinE()`; exact value `ONLINE`.
- Candidate filters: `withCodeIsCounteR()` and `withCodeIsNotCounteR()`; exact value `COUNTER`.
- Scalar predicates: `withCodeIs`, `withCodeIsNot`, `withCodeGreaterThan`, `withCodeGreaterThanOrEqualTo`, `withCodeLessThan`, `withCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withCodeBetween(lower, upper)`, `withCodeIn(std::span<const String>)`, `withCodeNotIn(std::span<const String>)`, `withCodeIsNull()`, `withCodeIsNotNull()`.
- Projection/order/group: `selectCode()`, `orderByCodeAsc()`, `orderByCodeDesc()`, `groupByCode()`.
- Group/count: `groupByCode()`, `groupByCodeAs(alias)`, `groupByCodeWithFunction(alias, function)`, `countCode()` and `countCodeAs(alias)`.
- Scalar aggregate: `sumCode()` uses alias `"sum_code"`; `sumCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCode()` uses alias `"avg_code"`; `avgCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCode()` uses alias `"min_code"`; `minCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCode()` uses alias `"max_code"`; `maxCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withCodeContaining(text)`, `withCodeStartingWith(text)`, `withCodeEndingWith(text)`.
Field Assist: [sales_channel.code](assist/sales_channel/fields/code.md).

- Model: `color()`; Managed by model seed reconciliation. Changed `changedColor()`; evaluation `evalColor()`; expression `getColor()`.
- Candidate filters: `withColorIsValue156a78()` and `withColorIsNotValue156a78()`; exact value `#156A78`.
- Candidate filters: `withColorIsB75f28()` and `withColorIsNotB75f28()`; exact value `#B75F28`.
- Scalar predicates: `withColorIs`, `withColorIsNot`, `withColorGreaterThan`, `withColorGreaterThanOrEqualTo`, `withColorLessThan`, `withColorLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withColorBetween(lower, upper)`, `withColorIn(std::span<const String>)`, `withColorNotIn(std::span<const String>)`, `withColorIsNull()`, `withColorIsNotNull()`.
- Projection/order/group: `selectColor()`, `orderByColorAsc()`, `orderByColorDesc()`, `groupByColor()`.
- Group/count: `groupByColor()`, `groupByColorAs(alias)`, `groupByColorWithFunction(alias, function)`, `countColor()` and `countColorAs(alias)`.
- Scalar aggregate: `sumColor()` uses alias `"sum_color"`; `sumColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgColor()` uses alias `"avg_color"`; `avgColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minColor()` uses alias `"min_color"`; `minColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxColor()` uses alias `"max_color"`; `maxColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withColorContaining(text)`, `withColorStartingWith(text)`, `withColorEndingWith(text)`.
Field Assist: [sales_channel.color](assist/sales_channel/fields/color.md).

- Model: `displayOrder()`; Managed by model seed reconciliation. Changed `changedDisplayOrder()`; evaluation `evalDisplayOrder()`; expression `getDisplayOrder()`.
- Candidate filters: `withDisplayOrderIsValue1()` and `withDisplayOrderIsNotValue1()`; exact value `1`.
- Candidate filters: `withDisplayOrderIsValue2()` and `withDisplayOrderIsNotValue2()`; exact value `2`.
- Scalar predicates: `withDisplayOrderIs`, `withDisplayOrderIsNot`, `withDisplayOrderGreaterThan`, `withDisplayOrderGreaterThanOrEqualTo`, `withDisplayOrderLessThan`, `withDisplayOrderLessThanOrEqualTo`. Arguments: `const Decimal&`.
- Range/set/null predicates: `withDisplayOrderBetween(lower, upper)`, `withDisplayOrderIn(std::span<const Decimal>)`, `withDisplayOrderNotIn(std::span<const Decimal>)`, `withDisplayOrderIsNull()`, `withDisplayOrderIsNotNull()`.
- Projection/order/group: `selectDisplayOrder()`, `orderByDisplayOrderAsc()`, `orderByDisplayOrderDesc()`, `groupByDisplayOrder()`.
- Group/count: `groupByDisplayOrder()`, `groupByDisplayOrderAs(alias)`, `groupByDisplayOrderWithFunction(alias, function)`, `countDisplayOrder()` and `countDisplayOrderAs(alias)`.
- Scalar aggregate: `sumDisplayOrder()` uses alias `"sum_display_order"`; `sumDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgDisplayOrder()` uses alias `"avg_display_order"`; `avgDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minDisplayOrder()` uses alias `"min_display_order"`; `minDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxDisplayOrder()` uses alias `"max_display_order"`; `maxDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationDisplayOrder()` and `standardDeviationDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationDisplayOrder()` and `squareRootOfPopulationStandardDeviationDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceDisplayOrder()` and `sampleVarianceDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceDisplayOrder()` and `samplePopulationVarianceDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [sales_channel.display_order](assist/sales_channel/fields/display_order.md).

- Model: `progress()`; Managed by model seed reconciliation. Changed `changedProgress()`; evaluation `evalProgress()`; expression `getProgress()`.
- Candidate filters: `withProgressIsValue0()` and `withProgressIsNotValue0()`; exact value `0`.
- Scalar predicates: `withProgressIs`, `withProgressIsNot`, `withProgressGreaterThan`, `withProgressGreaterThanOrEqualTo`, `withProgressLessThan`, `withProgressLessThanOrEqualTo`. Arguments: `const Decimal&`.
- Range/set/null predicates: `withProgressBetween(lower, upper)`, `withProgressIn(std::span<const Decimal>)`, `withProgressNotIn(std::span<const Decimal>)`, `withProgressIsNull()`, `withProgressIsNotNull()`.
- Projection/order/group: `selectProgress()`, `orderByProgressAsc()`, `orderByProgressDesc()`, `groupByProgress()`.
- Group/count: `groupByProgress()`, `groupByProgressAs(alias)`, `groupByProgressWithFunction(alias, function)`, `countProgress()` and `countProgressAs(alias)`.
- Scalar aggregate: `sumProgress()` uses alias `"sum_progress"`; `sumProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgProgress()` uses alias `"avg_progress"`; `avgProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minProgress()` uses alias `"min_progress"`; `minProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxProgress()` uses alias `"max_progress"`; `maxProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationProgress()` and `standardDeviationProgressAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationProgress()` and `squareRootOfPopulationStandardDeviationProgressAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceProgress()` and `sampleVarianceProgressAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceProgress()` and `samplePopulationVarianceProgressAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [sales_channel.progress](assist/sales_channel/fields/progress.md).

- Model: `version()`; Managed by model seed reconciliation. Changed `changedVersion()`; evaluation `evalVersion()`; expression `getVersion()`.
- Scalar predicates: `withVersionIs`, `withVersionIsNot`, `withVersionGreaterThan`, `withVersionGreaterThanOrEqualTo`, `withVersionLessThan`, `withVersionLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withVersionBetween(lower, upper)`, `withVersionIn(std::span<const std::int64_t>)`, `withVersionNotIn(std::span<const std::int64_t>)`, `withVersionIsNull()`, `withVersionIsNotNull()`.
- Projection/order/group: `selectVersion()`, `orderByVersionAsc()`, `orderByVersionDesc()`, `groupByVersion()`.
- Group/count: `groupByVersion()`, `groupByVersionAs(alias)`, `groupByVersionWithFunction(alias, function)`, `countVersion()` and `countVersionAs(alias)`.
- Scalar aggregate: `sumVersion()` uses alias `"sum_version"`; `sumVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgVersion()` uses alias `"avg_version"`; `avgVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minVersion()` uses alias `"min_version"`; `minVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxVersion()` uses alias `"max_version"`; `maxVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_channel.version](assist/sales_channel/fields/version.md).

- Model relation evaluation: `evalRetailGroup()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalSalesOrderList()`; query view handle: `salesOrderListHandle()`.
- Reverse relation: `salesOrderList()` returns SmartList<SalesOrder>&; query `selectSalesOrderList()`, `selectSalesOrderListWith(SalesOrderRequest<P>)`, `withSalesOrderList(SalesOrderRequest<P>)`; expression `getSalesOrderList()`.
Field Assist: [sales_channel.sales_order_list](assist/sales_channel/fields/sales_order_list.md).

## OrderStatus
Progressive workflows: [Write](assist/order_status/write.md), [Query](assist/order_status/query.md), [List page](assist/order_status/list_page.md), [Stream](assist/order_status/stream.md), [E reads](assist/order_status/expression.md).

Entries: `Q.orderStatuses()` and `Q.orderStatusesMinimal()`. Evaluation: `E::orderStatus(entity)`.

Live roll-up: `source.rollUpTo...()` creates and returns the declared parent request; `source.rollUpTo...With(parent)` returns that parent's result type. Both source and parent must be unpurposed. Pass `std::move(parent)` to transfer its live publication identity; an ordinary value copy freezes its current selection. QuerySelection, SelectQuery and requests for a different model are not roll-up inputs. Later parent modifiers remain visible to the linked source, including nested roll-ups. Execution resolves live targets when first polled, not when an unpolled operation is created. All inputs retain checked Context and allocation-domain requirements; cross-domain retention requires an explicit destination copy.
Matching and scalar relation statistics: with...Matching/without...Matching and field-statistic ...As methods accept unpurposed generated requests, QuerySelection or SelectQuery values. Matching embeds the bare query but retains complete filter metadata; its descriptor always comes from the declared relationship target. Field statistics materialize the selection before adding the aggregate, preserving the original fresh-selection options boundary. SQLite errors for unsupported statistical functions remain errors. Generated multi-step modifiers publish their complete operation metadata together after successful completion.
Relation analysis inputs: facetBy...As/AsWithOptions, groupBy...With/WithDetailsFrom, count...With, statsFrom.../As and reverse groupBy...WithDetails accept unpurposed generated requests, QuerySelection and SelectQuery values. Capture preserves complete selection metadata and snapshots without executing a child executor. Requests must share the checked Context binding; all inputs require the destination allocation domain or an explicit destination copy, including User-to-Global capture. Facet children need a nonblank comment at execution. Matching, roll-up and field-statistic methods retain separate conversion contracts.
Relation selection: `select...With(child)` accepts unpurposed requests from the same or another generated domain, or explicit QuerySelection/SelectQuery values. The runtime captures the materialized selection, including its options, without invoking a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Value inputs are kernel borrows and must remain alive through capture. Target-specific request overloads delegate to the same runtime capture and lifetime checks.
Child enhancement: `enhanceChild(child)` accepts an unpurposed request from the same or another generated domain, or explicit QuerySelection/SelectQuery values. It snapshots the complete selection and options without executing a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Ordinary wrapper captures preserve binding checks; explicit core values follow the kernel borrow contract.
Inheritance/query metadata: `matchTypes(types)` accepts Value spans and constrained input ranges, snapshots values into the bound Context and consumes single-pass ranges once. `withTypeGroup()`, `enhanceChild(request)`, `enhanceChildrenIfNeeded()` and `Q.orderStatusesWithChildren()`. The with-children entry clears slicing, includes self fields and descendants, and does not apply the default live-version filter.

Entity helpers: `OrderStatus::withId(user_context, id)` constructs a U64 Value in the explicit UserContext domain. `isLoaded(field)` reads scalar/relation availability; `setLoadState(state)` copies into the model's allocation domain and validates its indexed layout before replacement. An incompatible layout throws and preserves the old state; changing availability does not change field values or stage mutations.

Readonly runtime identity: `runtimeType()` reports the admitted next subtype or this model's static identity. A parent query still returns its declared C++ model; this hint does not select another repository, Checker or mutation owner. `Type` is validated before native fields and is omitted from ordinary dynamic properties and mutation values. Only the native view and its declared direct children are accepted; a deeper descendant is not a direct view. Missing/ordinary NULL retains no hint; wrong types and unknown names fail explicitly. JSON presentation retains an installed hint. Copies and shared-graph attachment preserve the loaded view; Context lifetime and explicit destination-copy requirements still apply.
General query: `withDeletedRows()`, `deletedRowsOnly()`, `appendSearchCriteria(expr)` and `filterProperty(left, FieldOperator, right)` preserve the source filter rules. `pageOffset(offset, size)`, `pageNumber(number, size)`, `pageDefault(number)`, `offsetOnly(offset)` and `top(size)` are available before/after purpose. Field `unselect...` methods preserve independent aliases; raw SQL methods follow the source explicit trusted-segment API and require application-controlled SQL.

Generic scalar criteria: the field's predicate prefix accepts `(FieldOperator, inputs)` where inputs is a range of values convertible to core Value. `create...Criteria(op, inputs)` is a const method on a bound request and returns `Ref<Expr>` in its allocation scope; append it with `appendSearchCriteria(criteria)` without another Context argument. Foreign UserContext IDs are rejected; use an explicit destination copy. Before/After and BetweenRange helpers retain source comparison and inclusive range semantics. These helpers are not generated for version, Boolean, object-reference or Business-ID fields where the original template omits them.

Scalar membership: source-supported `...In(inputs)` and `...NotIn(inputs)` accept input ranges whose elements convert to core Value, including arrays, vectors, spans and single-pass ranges. Values are copied into the bound request's allocator. Existing typed span overloads remain. The generic range overloads are omitted for Boolean, version, object-reference and Business-ID fields; Business-ID methods keep their distinct typed values. Neither route adds another Context argument.
Scalar comparisons: ordinary scalar Is/IsNot and non-ID ordered/Between methods also accept values constructible as core Value. Between can use independently typed lower/upper operands. Existing field-typed overloads remain, and the new overloads copy payloads into the bound allocator. Boolean/version/object-reference/Business-ID fields retain their separate contracts; unsupported values fail in constraints.
Text predicates: source-selected sound-like methods accept Value-constructible operands as well as text. Contains/start/end variants keep their text-only inputs. Generic sound-like overloads are omitted for large-text/password/Business-ID fields. Optional values are not implicitly converted to Value; use an explicit supported Value NULL or TypedNull when the intended criterion needs NULL. Numeric select...WithFunction helpers construct aggregate projections, and unselect removes the plain/raw field projection while preserving independent aliases and aggregates. SQLite rejects unsupported aggregate functions. SQLite rejects deferred GBK collation explicitly.
Current request state: `coreQuery()` returns an independent bare core snapshot; `query()` retains the integrated C++ representation. `queryOptions()` and `selection()` capture complete allocator-aware state. `std::move(request).intoQuery()` consumes the complete selection, applying options and child enhancements as in Rust 8.2.0. A consumed request rejects access. Destroy captured values before their Context closes, or explicitly deep-copy them into a destination scope; none of these operations extends Context lifetime or grants execution authority.
Relationship analysis: forward `groupBy...With(child)`, `groupBy...WithDetails()` and `groupBy...WithDetailsFrom(child)` use matching object queries. Forward/reverse `have...`, `haveNo...`, `with...Matching(child)` and `without...Matching(child)` preserve source membership semantics. Reverse collection `count...`, `count...As(alias)`, `count...With(alias, child)`, `statsFrom...As(alias, child)` and centrally named field aggregates attach results during executeForList/One/Page. executeForRows retains requested object grouping, relation aggregates, child enhancements and continuous aggregates through the shared row-enhancement runtime. Facets retain their separate execution contract.

Facet: `facetByRetailGroupAs(name, child)` defaults to all facets; `facetByRetailGroupAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Current aggregation: `groupBy`, `count`, `countAs`, typed field aggregates, `having`, `addAggregate` and selected-result ordering delegate to the shared runtime. SQLite implements the qualified standard-deviation, variance and bitwise kernels. Unsupported functions and deferred GBK collation fail explicitly. Read aggregate rows through `executeForRows(user_context)`; cache methods retain their source metadata and do not install an external cache integration.
Execution: `executeForCount(user_context)` returns an unsliced count; `executeForExists(user_context)` retains the query offset and limits to one compact row; `executeForFirst(user_context)` has the same first-or-empty contract as `executeForOne`. `executeForPage(user_context, offset, limit)` returns a typed list with total count. These methods require purpose and nonblank comment; only UserContext supplies runtime dependencies.

Typed JSON presentation: after `module(user_context).apply_to(user_context)`, decode with `user_context.decode_json_entity<OrderStatus>(value)` or `user_context.decode_json_entities<OrderStatus>(array)`. Both return Result and delegate to the shared installed-metadata runtime. Read back with `std::move(entity).into_json(user_context.memory_resource())`; nested loaded views preserve omitted fields, NULL and empty lists. Input cannot authorize a save or replace authoritative database loading. Persistent # fields and incoming runtime state are rejected.

Dynamic JSON: `filterWithJson(text)` applies model-aware self/foreign-key filters, dotted forward/reverse relation membership, `_orderBy`, `_start`, `_size`, `_pageSize` and `_page`. Read the [value and control rules](#dynamic-json-value-and-control-rules) before composing filters: array shape and first-element type select the operator, and unknown fields add no restriction.

Result adaptation: `returnType<Model>()` changes decoding and keeps the source query identity, projections and Context. `newEntity(user_context)` still creates OrderStatus. Result fields require appropriate projections/enhancements; adaptation does not load fields or issue SQL.

Current creation: `newEntity(user_context)` reserves a typed identity before constructing and binding the new model mutation state. Allocation failure propagates before construction. The source model retains its declared ID namespace and Context graph. Creation does not save or authorize persistence.
Fix provenance: where a model declares Context-root, Business-ID or clock fixes, Fix evidence identifies the canonical model independently of descriptor overrides. The generated Checker passes that same model identity to Business-ID allocation. Context-root assignments remain owned by trusted Context/Checker setup.

Request result markers: `returnType<T>()` accepts a non-Entity marker for request construction, inspection and composition without allocating a T. All execution methods, including compact rows/count/exists, and `newEntity(user_context)` require an Entity result. Restore an Entity marker before purpose/execution; source identity, Context binding and explicit destination-copy rules remain unchanged.

- Model: `retailGroupId()`; Managed by model seed reconciliation. Changed `changedRetailGroupId()`; evaluation `evalRetailGroupId()`; expression `getRetailGroupId()`.
- Scalar predicates: `withRetailGroupIs`, `withRetailGroupIsNot`, `withRetailGroupGreaterThan`, `withRetailGroupGreaterThanOrEqualTo`, `withRetailGroupLessThan`, `withRetailGroupLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withRetailGroupBetween(lower, upper)`, `withRetailGroupIn(std::span<const std::uint64_t>)`, `withRetailGroupNotIn(std::span<const std::uint64_t>)`, `withRetailGroupIsNull()`, `withRetailGroupIsNotNull()`.
- Projection/order/group: `selectRetailGroupId()`, `orderByRetailGroupIdAsc()`, `orderByRetailGroupIdDesc()`, `groupByRetailGroup()`.
- Group/count: `groupByRetailGroup()`, `groupByRetailGroupAs(alias)`, `groupByRetailGroupWithFunction(alias, function)`, `countRetailGroup()` and `countRetailGroupAs(alias)`.
- Forward relation: `retailGroup()` returns const RetailGroup*, `updateRetailGroup(const RetailGroup&)`; query `selectRetailGroup()`, `selectRetailGroupWith(RetailGroupRequest<P>)`, `withRetailGroup(RetailGroupRequest<P>)`; expression `getRetailGroup()`.
Field Assist: [order_status.retail_group](assist/order_status/fields/retail_group.md).

- Model: `id()`; Managed by model seed reconciliation. Changed `changedId()`; evaluation `evalId()`; expression `getId()`.
- Candidate filters: `withIdIsValue1001()` and `withIdIsNotValue1001()`; exact value `1001`.
- Candidate filters: `withIdIsValue1002()` and `withIdIsNotValue1002()`; exact value `1002`.
- Candidate filters: `withIdIsValue1003()` and `withIdIsNotValue1003()`; exact value `1003`.
- Candidate filters: `withIdIsValue1004()` and `withIdIsNotValue1004()`; exact value `1004`.
- Scalar predicates: `withIdIs`, `withIdIsNot`, `withIdGreaterThan`, `withIdGreaterThanOrEqualTo`, `withIdLessThan`, `withIdLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withIdBetween(lower, upper)`, `withIdIn(std::span<const std::uint64_t>)`, `withIdNotIn(std::span<const std::uint64_t>)`, `withIdIsNull()`, `withIdIsNotNull()`.
- Projection/order/group: `selectId()`, `orderByIdAsc()`, `orderByIdDesc()`, `groupById()`.
- Group/count: `groupById()`, `groupByIdAs(alias)`, `groupByIdWithFunction(alias, function)`, `countId()` and `countIdAs(alias)`.
- Scalar aggregate: `sumId()` uses alias `"sum_id"`; `sumIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgId()` uses alias `"avg_id"`; `avgIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minId()` uses alias `"min_id"`; `minIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxId()` uses alias `"max_id"`; `maxIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [order_status.id](assist/order_status/fields/id.md).

- Model: `name()`; Managed by model seed reconciliation. Changed `changedName()`; evaluation `evalName()`; expression `getName()`.
- Candidate filters: `withNameIsDraft()` and `withNameIsNotDraft()`; exact value `Draft`.
- Candidate filters: `withNameIsConfirmed()` and `withNameIsNotConfirmed()`; exact value `Confirmed`.
- Candidate filters: `withNameIsPaid()` and `withNameIsNotPaid()`; exact value `Paid`.
- Candidate filters: `withNameIsCancelled()` and `withNameIsNotCancelled()`; exact value `Cancelled`.
- Scalar predicates: `withNameIs`, `withNameIsNot`, `withNameGreaterThan`, `withNameGreaterThanOrEqualTo`, `withNameLessThan`, `withNameLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withNameBetween(lower, upper)`, `withNameIn(std::span<const String>)`, `withNameNotIn(std::span<const String>)`, `withNameIsNull()`, `withNameIsNotNull()`.
- Projection/order/group: `selectName()`, `orderByNameAsc()`, `orderByNameDesc()`, `groupByName()`.
- Group/count: `groupByName()`, `groupByNameAs(alias)`, `groupByNameWithFunction(alias, function)`, `countName()` and `countNameAs(alias)`.
- Scalar aggregate: `sumName()` uses alias `"sum_name"`; `sumNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgName()` uses alias `"avg_name"`; `avgNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minName()` uses alias `"min_name"`; `minNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxName()` uses alias `"max_name"`; `maxNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withNameContaining(text)`, `withNameStartingWith(text)`, `withNameEndingWith(text)`.
Field Assist: [order_status.name](assist/order_status/fields/name.md).

- Model: `code()`; Managed by model seed reconciliation. Changed `changedCode()`; evaluation `evalCode()`; expression `getCode()`.
- Candidate filters: `withCodeIsDrafT()` and `withCodeIsNotDrafT()`; exact value `DRAFT`.
- Candidate filters: `withCodeIsConfirmeD()` and `withCodeIsNotConfirmeD()`; exact value `CONFIRMED`.
- Candidate filters: `withCodeIsPaiD()` and `withCodeIsNotPaiD()`; exact value `PAID`.
- Candidate filters: `withCodeIsCancelleD()` and `withCodeIsNotCancelleD()`; exact value `CANCELLED`.
- Scalar predicates: `withCodeIs`, `withCodeIsNot`, `withCodeGreaterThan`, `withCodeGreaterThanOrEqualTo`, `withCodeLessThan`, `withCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withCodeBetween(lower, upper)`, `withCodeIn(std::span<const String>)`, `withCodeNotIn(std::span<const String>)`, `withCodeIsNull()`, `withCodeIsNotNull()`.
- Projection/order/group: `selectCode()`, `orderByCodeAsc()`, `orderByCodeDesc()`, `groupByCode()`.
- Group/count: `groupByCode()`, `groupByCodeAs(alias)`, `groupByCodeWithFunction(alias, function)`, `countCode()` and `countCodeAs(alias)`.
- Scalar aggregate: `sumCode()` uses alias `"sum_code"`; `sumCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCode()` uses alias `"avg_code"`; `avgCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCode()` uses alias `"min_code"`; `minCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCode()` uses alias `"max_code"`; `maxCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withCodeContaining(text)`, `withCodeStartingWith(text)`, `withCodeEndingWith(text)`.
Field Assist: [order_status.code](assist/order_status/fields/code.md).

- Model: `color()`; Managed by model seed reconciliation. Changed `changedColor()`; evaluation `evalColor()`; expression `getColor()`.
- Candidate filters: `withColorIsValue687386()` and `withColorIsNotValue687386()`; exact value `#687386`.
- Candidate filters: `withColorIsValue415dc5()` and `withColorIsNotValue415dc5()`; exact value `#415DC5`.
- Candidate filters: `withColorIsValue11744E()` and `withColorIsNotValue11744E()`; exact value `#11744E`.
- Candidate filters: `withColorIsA04b36()` and `withColorIsNotA04b36()`; exact value `#A04B36`.
- Scalar predicates: `withColorIs`, `withColorIsNot`, `withColorGreaterThan`, `withColorGreaterThanOrEqualTo`, `withColorLessThan`, `withColorLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withColorBetween(lower, upper)`, `withColorIn(std::span<const String>)`, `withColorNotIn(std::span<const String>)`, `withColorIsNull()`, `withColorIsNotNull()`.
- Projection/order/group: `selectColor()`, `orderByColorAsc()`, `orderByColorDesc()`, `groupByColor()`.
- Group/count: `groupByColor()`, `groupByColorAs(alias)`, `groupByColorWithFunction(alias, function)`, `countColor()` and `countColorAs(alias)`.
- Scalar aggregate: `sumColor()` uses alias `"sum_color"`; `sumColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgColor()` uses alias `"avg_color"`; `avgColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minColor()` uses alias `"min_color"`; `minColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxColor()` uses alias `"max_color"`; `maxColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withColorContaining(text)`, `withColorStartingWith(text)`, `withColorEndingWith(text)`.
Field Assist: [order_status.color](assist/order_status/fields/color.md).

- Model: `displayOrder()`; Managed by model seed reconciliation. Changed `changedDisplayOrder()`; evaluation `evalDisplayOrder()`; expression `getDisplayOrder()`.
- Candidate filters: `withDisplayOrderIsValue1()` and `withDisplayOrderIsNotValue1()`; exact value `1`.
- Candidate filters: `withDisplayOrderIsValue2()` and `withDisplayOrderIsNotValue2()`; exact value `2`.
- Candidate filters: `withDisplayOrderIsValue3()` and `withDisplayOrderIsNotValue3()`; exact value `3`.
- Candidate filters: `withDisplayOrderIsValue4()` and `withDisplayOrderIsNotValue4()`; exact value `4`.
- Scalar predicates: `withDisplayOrderIs`, `withDisplayOrderIsNot`, `withDisplayOrderGreaterThan`, `withDisplayOrderGreaterThanOrEqualTo`, `withDisplayOrderLessThan`, `withDisplayOrderLessThanOrEqualTo`. Arguments: `const Decimal&`.
- Range/set/null predicates: `withDisplayOrderBetween(lower, upper)`, `withDisplayOrderIn(std::span<const Decimal>)`, `withDisplayOrderNotIn(std::span<const Decimal>)`, `withDisplayOrderIsNull()`, `withDisplayOrderIsNotNull()`.
- Projection/order/group: `selectDisplayOrder()`, `orderByDisplayOrderAsc()`, `orderByDisplayOrderDesc()`, `groupByDisplayOrder()`.
- Group/count: `groupByDisplayOrder()`, `groupByDisplayOrderAs(alias)`, `groupByDisplayOrderWithFunction(alias, function)`, `countDisplayOrder()` and `countDisplayOrderAs(alias)`.
- Scalar aggregate: `sumDisplayOrder()` uses alias `"sum_display_order"`; `sumDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgDisplayOrder()` uses alias `"avg_display_order"`; `avgDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minDisplayOrder()` uses alias `"min_display_order"`; `minDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxDisplayOrder()` uses alias `"max_display_order"`; `maxDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationDisplayOrder()` and `standardDeviationDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationDisplayOrder()` and `squareRootOfPopulationStandardDeviationDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceDisplayOrder()` and `sampleVarianceDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceDisplayOrder()` and `samplePopulationVarianceDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [order_status.display_order](assist/order_status/fields/display_order.md).

- Model: `progress()`; Managed by model seed reconciliation. Changed `changedProgress()`; evaluation `evalProgress()`; expression `getProgress()`.
- Candidate filters: `withProgressIsValue0()` and `withProgressIsNotValue0()`; exact value `0`.
- Candidate filters: `withProgressIsValue50()` and `withProgressIsNotValue50()`; exact value `50`.
- Candidate filters: `withProgressIsValue100()` and `withProgressIsNotValue100()`; exact value `100`.
- Scalar predicates: `withProgressIs`, `withProgressIsNot`, `withProgressGreaterThan`, `withProgressGreaterThanOrEqualTo`, `withProgressLessThan`, `withProgressLessThanOrEqualTo`. Arguments: `const Decimal&`.
- Range/set/null predicates: `withProgressBetween(lower, upper)`, `withProgressIn(std::span<const Decimal>)`, `withProgressNotIn(std::span<const Decimal>)`, `withProgressIsNull()`, `withProgressIsNotNull()`.
- Projection/order/group: `selectProgress()`, `orderByProgressAsc()`, `orderByProgressDesc()`, `groupByProgress()`.
- Group/count: `groupByProgress()`, `groupByProgressAs(alias)`, `groupByProgressWithFunction(alias, function)`, `countProgress()` and `countProgressAs(alias)`.
- Scalar aggregate: `sumProgress()` uses alias `"sum_progress"`; `sumProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgProgress()` uses alias `"avg_progress"`; `avgProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minProgress()` uses alias `"min_progress"`; `minProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxProgress()` uses alias `"max_progress"`; `maxProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationProgress()` and `standardDeviationProgressAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationProgress()` and `squareRootOfPopulationStandardDeviationProgressAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceProgress()` and `sampleVarianceProgressAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceProgress()` and `samplePopulationVarianceProgressAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [order_status.progress](assist/order_status/fields/progress.md).

- Model: `version()`; Managed by model seed reconciliation. Changed `changedVersion()`; evaluation `evalVersion()`; expression `getVersion()`.
- Scalar predicates: `withVersionIs`, `withVersionIsNot`, `withVersionGreaterThan`, `withVersionGreaterThanOrEqualTo`, `withVersionLessThan`, `withVersionLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withVersionBetween(lower, upper)`, `withVersionIn(std::span<const std::int64_t>)`, `withVersionNotIn(std::span<const std::int64_t>)`, `withVersionIsNull()`, `withVersionIsNotNull()`.
- Projection/order/group: `selectVersion()`, `orderByVersionAsc()`, `orderByVersionDesc()`, `groupByVersion()`.
- Group/count: `groupByVersion()`, `groupByVersionAs(alias)`, `groupByVersionWithFunction(alias, function)`, `countVersion()` and `countVersionAs(alias)`.
- Scalar aggregate: `sumVersion()` uses alias `"sum_version"`; `sumVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgVersion()` uses alias `"avg_version"`; `avgVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minVersion()` uses alias `"min_version"`; `minVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxVersion()` uses alias `"max_version"`; `maxVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [order_status.version](assist/order_status/fields/version.md).

- Model relation evaluation: `evalRetailGroup()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalSalesOrderList()`; query view handle: `salesOrderListHandle()`.
- Reverse relation: `salesOrderList()` returns SmartList<SalesOrder>&; query `selectSalesOrderList()`, `selectSalesOrderListWith(SalesOrderRequest<P>)`, `withSalesOrderList(SalesOrderRequest<P>)`; expression `getSalesOrderList()`.
Field Assist: [order_status.sales_order_list](assist/order_status/fields/sales_order_list.md).

## SalesOrder
Progressive workflows: [Write](assist/sales_order/write.md), [Query](assist/sales_order/query.md), [List page](assist/sales_order/list_page.md), [Stream](assist/sales_order/stream.md), [E reads](assist/sales_order/expression.md).

Entries: `Q.salesOrders()` and `Q.salesOrdersMinimal()`. Evaluation: `E::salesOrder(entity)`.

Live roll-up: `source.rollUpTo...()` creates and returns the declared parent request; `source.rollUpTo...With(parent)` returns that parent's result type. Both source and parent must be unpurposed. Pass `std::move(parent)` to transfer its live publication identity; an ordinary value copy freezes its current selection. QuerySelection, SelectQuery and requests for a different model are not roll-up inputs. Later parent modifiers remain visible to the linked source, including nested roll-ups. Execution resolves live targets when first polled, not when an unpolled operation is created. All inputs retain checked Context and allocation-domain requirements; cross-domain retention requires an explicit destination copy.
Matching and scalar relation statistics: with...Matching/without...Matching and field-statistic ...As methods accept unpurposed generated requests, QuerySelection or SelectQuery values. Matching embeds the bare query but retains complete filter metadata; its descriptor always comes from the declared relationship target. Field statistics materialize the selection before adding the aggregate, preserving the original fresh-selection options boundary. SQLite errors for unsupported statistical functions remain errors. Generated multi-step modifiers publish their complete operation metadata together after successful completion.
Relation analysis inputs: facetBy...As/AsWithOptions, groupBy...With/WithDetailsFrom, count...With, statsFrom.../As and reverse groupBy...WithDetails accept unpurposed generated requests, QuerySelection and SelectQuery values. Capture preserves complete selection metadata and snapshots without executing a child executor. Requests must share the checked Context binding; all inputs require the destination allocation domain or an explicit destination copy, including User-to-Global capture. Facet children need a nonblank comment at execution. Matching, roll-up and field-statistic methods retain separate conversion contracts.
Relation selection: `select...With(child)` accepts unpurposed requests from the same or another generated domain, or explicit QuerySelection/SelectQuery values. The runtime captures the materialized selection, including its options, without invoking a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Value inputs are kernel borrows and must remain alive through capture. Target-specific request overloads delegate to the same runtime capture and lifetime checks.
Child enhancement: `enhanceChild(child)` accepts an unpurposed request from the same or another generated domain, or explicit QuerySelection/SelectQuery values. It snapshots the complete selection and options without executing a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Ordinary wrapper captures preserve binding checks; explicit core values follow the kernel borrow contract.
Inheritance/query metadata: `matchTypes(types)` accepts Value spans and constrained input ranges, snapshots values into the bound Context and consumes single-pass ranges once. `withTypeGroup()`, `enhanceChild(request)`, `enhanceChildrenIfNeeded()` and `Q.salesOrdersWithChildren()`. The with-children entry clears slicing, includes self fields and descendants, and does not apply the default live-version filter.

Entity helpers: `SalesOrder::withId(user_context, id)` constructs a U64 Value in the explicit UserContext domain. `isLoaded(field)` reads scalar/relation availability; `setLoadState(state)` copies into the model's allocation domain and validates its indexed layout before replacement. An incompatible layout throws and preserves the old state; changing availability does not change field values or stage mutations.

Readonly runtime identity: `runtimeType()` reports the admitted next subtype or this model's static identity. A parent query still returns its declared C++ model; this hint does not select another repository, Checker or mutation owner. `Type` is validated before native fields and is omitted from ordinary dynamic properties and mutation values. Only the native view and its declared direct children are accepted; a deeper descendant is not a direct view. Missing/ordinary NULL retains no hint; wrong types and unknown names fail explicitly. JSON presentation retains an installed hint. Copies and shared-graph attachment preserve the loaded view; Context lifetime and explicit destination-copy requirements still apply.
General query: `withDeletedRows()`, `deletedRowsOnly()`, `appendSearchCriteria(expr)` and `filterProperty(left, FieldOperator, right)` preserve the source filter rules. `pageOffset(offset, size)`, `pageNumber(number, size)`, `pageDefault(number)`, `offsetOnly(offset)` and `top(size)` are available before/after purpose. Field `unselect...` methods preserve independent aliases; raw SQL methods follow the source explicit trusted-segment API and require application-controlled SQL.

Generic scalar criteria: the field's predicate prefix accepts `(FieldOperator, inputs)` where inputs is a range of values convertible to core Value. `create...Criteria(op, inputs)` is a const method on a bound request and returns `Ref<Expr>` in its allocation scope; append it with `appendSearchCriteria(criteria)` without another Context argument. Foreign UserContext IDs are rejected; use an explicit destination copy. Before/After and BetweenRange helpers retain source comparison and inclusive range semantics. These helpers are not generated for version, Boolean, object-reference or Business-ID fields where the original template omits them.

Scalar membership: source-supported `...In(inputs)` and `...NotIn(inputs)` accept input ranges whose elements convert to core Value, including arrays, vectors, spans and single-pass ranges. Values are copied into the bound request's allocator. Existing typed span overloads remain. The generic range overloads are omitted for Boolean, version, object-reference and Business-ID fields; Business-ID methods keep their distinct typed values. Neither route adds another Context argument.
Scalar comparisons: ordinary scalar Is/IsNot and non-ID ordered/Between methods also accept values constructible as core Value. Between can use independently typed lower/upper operands. Existing field-typed overloads remain, and the new overloads copy payloads into the bound allocator. Boolean/version/object-reference/Business-ID fields retain their separate contracts; unsupported values fail in constraints.
Text predicates: source-selected sound-like methods accept Value-constructible operands as well as text. Contains/start/end variants keep their text-only inputs. Generic sound-like overloads are omitted for large-text/password/Business-ID fields. Optional values are not implicitly converted to Value; use an explicit supported Value NULL or TypedNull when the intended criterion needs NULL. Numeric select...WithFunction helpers construct aggregate projections, and unselect removes the plain/raw field projection while preserving independent aliases and aggregates. SQLite rejects unsupported aggregate functions. SQLite rejects deferred GBK collation explicitly.
Current request state: `coreQuery()` returns an independent bare core snapshot; `query()` retains the integrated C++ representation. `queryOptions()` and `selection()` capture complete allocator-aware state. `std::move(request).intoQuery()` consumes the complete selection, applying options and child enhancements as in Rust 8.2.0. A consumed request rejects access. Destroy captured values before their Context closes, or explicitly deep-copy them into a destination scope; none of these operations extends Context lifetime or grants execution authority.
Relationship analysis: forward `groupBy...With(child)`, `groupBy...WithDetails()` and `groupBy...WithDetailsFrom(child)` use matching object queries. Forward/reverse `have...`, `haveNo...`, `with...Matching(child)` and `without...Matching(child)` preserve source membership semantics. Reverse collection `count...`, `count...As(alias)`, `count...With(alias, child)`, `statsFrom...As(alias, child)` and centrally named field aggregates attach results during executeForList/One/Page. executeForRows retains requested object grouping, relation aggregates, child enhancements and continuous aggregates through the shared row-enhancement runtime. Facets retain their separate execution contract.

Facet: `facetByRetailStoreAs(name, child)` defaults to all facets; `facetByRetailStoreAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Facet: `facetByMemberAccountAs(name, child)` defaults to all facets; `facetByMemberAccountAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Facet: `facetBySalesChannelAs(name, child)` defaults to all facets; `facetBySalesChannelAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Facet: `facetByOrderStatusAs(name, child)` defaults to all facets; `facetByOrderStatusAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Current aggregation: `groupBy`, `count`, `countAs`, typed field aggregates, `having`, `addAggregate` and selected-result ordering delegate to the shared runtime. SQLite implements the qualified standard-deviation, variance and bitwise kernels. Unsupported functions and deferred GBK collation fail explicitly. Read aggregate rows through `executeForRows(user_context)`; cache methods retain their source metadata and do not install an external cache integration.
Execution: `executeForCount(user_context)` returns an unsliced count; `executeForExists(user_context)` retains the query offset and limits to one compact row; `executeForFirst(user_context)` has the same first-or-empty contract as `executeForOne`. `executeForPage(user_context, offset, limit)` returns a typed list with total count. These methods require purpose and nonblank comment; only UserContext supplies runtime dependencies.

Typed JSON presentation: after `module(user_context).apply_to(user_context)`, decode with `user_context.decode_json_entity<SalesOrder>(value)` or `user_context.decode_json_entities<SalesOrder>(array)`. Both return Result and delegate to the shared installed-metadata runtime. Read back with `std::move(entity).into_json(user_context.memory_resource())`; nested loaded views preserve omitted fields, NULL and empty lists. Input cannot authorize a save or replace authoritative database loading. Persistent # fields and incoming runtime state are rejected.

Dynamic JSON: `filterWithJson(text)` applies model-aware self/foreign-key filters, dotted forward/reverse relation membership, `_orderBy`, `_start`, `_size`, `_pageSize` and `_page`. Read the [value and control rules](#dynamic-json-value-and-control-rules) before composing filters: array shape and first-element type select the operator, and unknown fields add no restriction.

Result adaptation: `returnType<Model>()` changes decoding and keeps the source query identity, projections and Context. `newEntity(user_context)` still creates SalesOrder. Result fields require appropriate projections/enhancements; adaptation does not load fields or issue SQL.

Current creation: `newEntity(user_context)` reserves a typed identity before constructing and binding the new model mutation state. Allocation failure propagates before construction. The source model retains its declared ID namespace and Context graph. Creation does not save or authorize persistence.
Fix provenance: where a model declares Context-root, Business-ID or clock fixes, Fix evidence identifies the canonical model independently of descriptor overrides. The generated Checker passes that same model identity to Business-ID allocation. Context-root assignments remain owned by trusted Context/Checker setup.

Request result markers: `returnType<T>()` accepts a non-Entity marker for request construction, inspection and composition without allocating a T. All execution methods, including compact rows/count/exists, and `newEntity(user_context)` require an Entity result. Restore an Entity marker before purpose/execution; source identity, Context binding and explicit destination-copy rules remain unchanged.

- Model: `id()`; Managed by the generated runtime. Changed `changedId()`; evaluation `evalId()`; expression `getId()`.
- Scalar predicates: `withIdIs`, `withIdIsNot`, `withIdGreaterThan`, `withIdGreaterThanOrEqualTo`, `withIdLessThan`, `withIdLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withIdBetween(lower, upper)`, `withIdIn(std::span<const std::uint64_t>)`, `withIdNotIn(std::span<const std::uint64_t>)`, `withIdIsNull()`, `withIdIsNotNull()`.
- Projection/order/group: `selectId()`, `orderByIdAsc()`, `orderByIdDesc()`, `groupById()`.
- Group/count: `groupById()`, `groupByIdAs(alias)`, `groupByIdWithFunction(alias, function)`, `countId()` and `countIdAs(alias)`.
- Scalar aggregate: `sumId()` uses alias `"sum_id"`; `sumIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgId()` uses alias `"avg_id"`; `avgIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minId()` uses alias `"min_id"`; `minIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxId()` uses alias `"max_id"`; `maxIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_order.id](assist/sales_order/fields/id.md).

- Model: `retailStoreId()` / `updateRetailStoreId(const std::uint64_t&)`; changed `changedRetailStoreId()`; evaluation `evalRetailStoreId()`; expression `getRetailStoreId()`.
- Scalar predicates: `withRetailStoreIs`, `withRetailStoreIsNot`, `withRetailStoreGreaterThan`, `withRetailStoreGreaterThanOrEqualTo`, `withRetailStoreLessThan`, `withRetailStoreLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withRetailStoreBetween(lower, upper)`, `withRetailStoreIn(std::span<const std::uint64_t>)`, `withRetailStoreNotIn(std::span<const std::uint64_t>)`, `withRetailStoreIsNull()`, `withRetailStoreIsNotNull()`.
- Projection/order/group: `selectRetailStoreId()`, `orderByRetailStoreIdAsc()`, `orderByRetailStoreIdDesc()`, `groupByRetailStore()`.
- Group/count: `groupByRetailStore()`, `groupByRetailStoreAs(alias)`, `groupByRetailStoreWithFunction(alias, function)`, `countRetailStore()` and `countRetailStoreAs(alias)`.
- Forward relation: `retailStore()` returns const RetailStore*, `updateRetailStore(const RetailStore&)`; query `selectRetailStore()`, `selectRetailStoreWith(RetailStoreRequest<P>)`, `withRetailStore(RetailStoreRequest<P>)`; expression `getRetailStore()`.
Field Assist: [sales_order.retail_store](assist/sales_order/fields/retail_store.md).

- Model: `memberAccountId()` / `updateMemberAccountId(const std::uint64_t&)`; changed `changedMemberAccountId()`; evaluation `evalMemberAccountId()`; expression `getMemberAccountId()`.
- Scalar predicates: `withMemberAccountIs`, `withMemberAccountIsNot`, `withMemberAccountGreaterThan`, `withMemberAccountGreaterThanOrEqualTo`, `withMemberAccountLessThan`, `withMemberAccountLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withMemberAccountBetween(lower, upper)`, `withMemberAccountIn(std::span<const std::uint64_t>)`, `withMemberAccountNotIn(std::span<const std::uint64_t>)`, `withMemberAccountIsNull()`, `withMemberAccountIsNotNull()`.
- Projection/order/group: `selectMemberAccountId()`, `orderByMemberAccountIdAsc()`, `orderByMemberAccountIdDesc()`, `groupByMemberAccount()`.
- Group/count: `groupByMemberAccount()`, `groupByMemberAccountAs(alias)`, `groupByMemberAccountWithFunction(alias, function)`, `countMemberAccount()` and `countMemberAccountAs(alias)`.
- Forward relation: `memberAccount()` returns const MemberAccount*, `updateMemberAccount(const MemberAccount&)`; query `selectMemberAccount()`, `selectMemberAccountWith(MemberAccountRequest<P>)`, `withMemberAccount(MemberAccountRequest<P>)`; expression `getMemberAccount()`.
Field Assist: [sales_order.member_account](assist/sales_order/fields/member_account.md).

- Model: `salesChannelId()`; constant ID assignment is internal; changed `changedSalesChannelId()`; evaluation `evalSalesChannelId()`; expression `getSalesChannelId()`.
- Candidate filters: `withSalesChannelIsOnline()` and `withSalesChannelIsNotOnline()`; exact value `1001`.
- Candidate model update: `updateSalesChannelToOnline()`; model and E check: `salesChannelIsOnline()`. E preserves NotLoaded and never performs SQL.
- Candidate filters: `withSalesChannelIsCounter()` and `withSalesChannelIsNotCounter()`; exact value `1002`.
- Candidate model update: `updateSalesChannelToCounter()`; model and E check: `salesChannelIsCounter()`. E preserves NotLoaded and never performs SQL.
- Scalar predicates: `withSalesChannelIs`, `withSalesChannelIsNot`, `withSalesChannelGreaterThan`, `withSalesChannelGreaterThanOrEqualTo`, `withSalesChannelLessThan`, `withSalesChannelLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withSalesChannelBetween(lower, upper)`, `withSalesChannelIn(std::span<const std::uint64_t>)`, `withSalesChannelNotIn(std::span<const std::uint64_t>)`, `withSalesChannelIsNull()`, `withSalesChannelIsNotNull()`.
- Projection/order/group: `selectSalesChannelId()`, `orderBySalesChannelIdAsc()`, `orderBySalesChannelIdDesc()`, `groupBySalesChannel()`.
- Group/count: `groupBySalesChannel()`, `groupBySalesChannelAs(alias)`, `groupBySalesChannelWithFunction(alias, function)`, `countSalesChannel()` and `countSalesChannelAs(alias)`.
- Forward relation: `salesChannel()` returns const SalesChannel*; constant assignment uses candidate update methods; query `selectSalesChannel()`, `selectSalesChannelWith(SalesChannelRequest<P>)`, `withSalesChannel(SalesChannelRequest<P>)`; expression `getSalesChannel()`.
Field Assist: [sales_order.sales_channel](assist/sales_order/fields/sales_channel.md).

- Model: `orderStatusId()`; constant ID assignment is internal; changed `changedOrderStatusId()`; evaluation `evalOrderStatusId()`; expression `getOrderStatusId()`.
- Candidate filters: `withOrderStatusIsDraft()` and `withOrderStatusIsNotDraft()`; exact value `1001`.
- Candidate model update: `updateOrderStatusToDraft()`; model and E check: `orderStatusIsDraft()`. E preserves NotLoaded and never performs SQL.
- Candidate filters: `withOrderStatusIsConfirmed()` and `withOrderStatusIsNotConfirmed()`; exact value `1002`.
- Candidate model update: `updateOrderStatusToConfirmed()`; model and E check: `orderStatusIsConfirmed()`. E preserves NotLoaded and never performs SQL.
- Candidate filters: `withOrderStatusIsPaid()` and `withOrderStatusIsNotPaid()`; exact value `1003`.
- Candidate model update: `updateOrderStatusToPaid()`; model and E check: `orderStatusIsPaid()`. E preserves NotLoaded and never performs SQL.
- Candidate filters: `withOrderStatusIsCancelled()` and `withOrderStatusIsNotCancelled()`; exact value `1004`.
- Candidate model update: `updateOrderStatusToCancelled()`; model and E check: `orderStatusIsCancelled()`. E preserves NotLoaded and never performs SQL.
- Scalar predicates: `withOrderStatusIs`, `withOrderStatusIsNot`, `withOrderStatusGreaterThan`, `withOrderStatusGreaterThanOrEqualTo`, `withOrderStatusLessThan`, `withOrderStatusLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withOrderStatusBetween(lower, upper)`, `withOrderStatusIn(std::span<const std::uint64_t>)`, `withOrderStatusNotIn(std::span<const std::uint64_t>)`, `withOrderStatusIsNull()`, `withOrderStatusIsNotNull()`.
- Projection/order/group: `selectOrderStatusId()`, `orderByOrderStatusIdAsc()`, `orderByOrderStatusIdDesc()`, `groupByOrderStatus()`.
- Group/count: `groupByOrderStatus()`, `groupByOrderStatusAs(alias)`, `groupByOrderStatusWithFunction(alias, function)`, `countOrderStatus()` and `countOrderStatusAs(alias)`.
- Forward relation: `orderStatus()` returns const OrderStatus*; constant assignment uses candidate update methods; query `selectOrderStatus()`, `selectOrderStatusWith(OrderStatusRequest<P>)`, `withOrderStatus(OrderStatusRequest<P>)`; expression `getOrderStatus()`.
Field Assist: [sales_order.order_status](assist/sales_order/fields/order_status.md).

- Model: `orderNumber()` / `updateOrderNumber(std::string_view)`; changed `changedOrderNumber()`; evaluation `evalOrderNumber()`; expression `getOrderNumber()`.
- Scalar predicates: `withOrderNumberIs`, `withOrderNumberIsNot`, `withOrderNumberGreaterThan`, `withOrderNumberGreaterThanOrEqualTo`, `withOrderNumberLessThan`, `withOrderNumberLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withOrderNumberBetween(lower, upper)`, `withOrderNumberIn(std::span<const String>)`, `withOrderNumberNotIn(std::span<const String>)`, `withOrderNumberIsNull()`, `withOrderNumberIsNotNull()`.
- Projection/order/group: `selectOrderNumber()`, `orderByOrderNumberAsc()`, `orderByOrderNumberDesc()`, `groupByOrderNumber()`.
- Group/count: `groupByOrderNumber()`, `groupByOrderNumberAs(alias)`, `groupByOrderNumberWithFunction(alias, function)`, `countOrderNumber()` and `countOrderNumberAs(alias)`.
- Scalar aggregate: `sumOrderNumber()` uses alias `"sum_order_number"`; `sumOrderNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgOrderNumber()` uses alias `"avg_order_number"`; `avgOrderNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minOrderNumber()` uses alias `"min_order_number"`; `minOrderNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxOrderNumber()` uses alias `"max_order_number"`; `maxOrderNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withOrderNumberContaining(text)`, `withOrderNumberStartingWith(text)`, `withOrderNumberEndingWith(text)`.
Field Assist: [sales_order.order_number](assist/sales_order/fields/order_number.md).

- Model: `businessDate()` / `updateBusinessDate(const Date&)`; changed `changedBusinessDate()`; evaluation `evalBusinessDate()`; expression `getBusinessDate()`.
- Scalar predicates: `withBusinessDateIs`, `withBusinessDateIsNot`, `withBusinessDateGreaterThan`, `withBusinessDateGreaterThanOrEqualTo`, `withBusinessDateLessThan`, `withBusinessDateLessThanOrEqualTo`. Arguments: `const Date&`.
- Range/set/null predicates: `withBusinessDateBetween(lower, upper)`, `withBusinessDateIn(std::span<const Date>)`, `withBusinessDateNotIn(std::span<const Date>)`, `withBusinessDateIsNull()`, `withBusinessDateIsNotNull()`.
- Projection/order/group: `selectBusinessDate()`, `orderByBusinessDateAsc()`, `orderByBusinessDateDesc()`, `groupByBusinessDate()`.
- Group/count: `groupByBusinessDate()`, `groupByBusinessDateAs(alias)`, `groupByBusinessDateWithFunction(alias, function)`, `countBusinessDate()` and `countBusinessDateAs(alias)`.
- Scalar aggregate: `sumBusinessDate()` uses alias `"sum_business_date"`; `sumBusinessDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgBusinessDate()` uses alias `"avg_business_date"`; `avgBusinessDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minBusinessDate()` uses alias `"min_business_date"`; `minBusinessDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxBusinessDate()` uses alias `"max_business_date"`; `maxBusinessDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_order.business_date](assist/sales_order/fields/business_date.md).

- Model: `currencyCode()` / `updateCurrencyCode(std::string_view)`; changed `changedCurrencyCode()`; evaluation `evalCurrencyCode()`; expression `getCurrencyCode()`.
- Scalar predicates: `withCurrencyCodeIs`, `withCurrencyCodeIsNot`, `withCurrencyCodeGreaterThan`, `withCurrencyCodeGreaterThanOrEqualTo`, `withCurrencyCodeLessThan`, `withCurrencyCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withCurrencyCodeBetween(lower, upper)`, `withCurrencyCodeIn(std::span<const String>)`, `withCurrencyCodeNotIn(std::span<const String>)`, `withCurrencyCodeIsNull()`, `withCurrencyCodeIsNotNull()`.
- Projection/order/group: `selectCurrencyCode()`, `orderByCurrencyCodeAsc()`, `orderByCurrencyCodeDesc()`, `groupByCurrencyCode()`.
- Group/count: `groupByCurrencyCode()`, `groupByCurrencyCodeAs(alias)`, `groupByCurrencyCodeWithFunction(alias, function)`, `countCurrencyCode()` and `countCurrencyCodeAs(alias)`.
- Scalar aggregate: `sumCurrencyCode()` uses alias `"sum_currency_code"`; `sumCurrencyCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCurrencyCode()` uses alias `"avg_currency_code"`; `avgCurrencyCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCurrencyCode()` uses alias `"min_currency_code"`; `minCurrencyCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCurrencyCode()` uses alias `"max_currency_code"`; `maxCurrencyCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withCurrencyCodeContaining(text)`, `withCurrencyCodeStartingWith(text)`, `withCurrencyCodeEndingWith(text)`.
Field Assist: [sales_order.currency_code](assist/sales_order/fields/currency_code.md).

- Model: `totalMinor()` / `updateTotalMinor(const std::int64_t&)`; changed `changedTotalMinor()`; evaluation `evalTotalMinor()`; expression `getTotalMinor()`.
- Scalar predicates: `withTotalMinorIs`, `withTotalMinorIsNot`, `withTotalMinorGreaterThan`, `withTotalMinorGreaterThanOrEqualTo`, `withTotalMinorLessThan`, `withTotalMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withTotalMinorBetween(lower, upper)`, `withTotalMinorIn(std::span<const std::int64_t>)`, `withTotalMinorNotIn(std::span<const std::int64_t>)`, `withTotalMinorIsNull()`, `withTotalMinorIsNotNull()`.
- Projection/order/group: `selectTotalMinor()`, `orderByTotalMinorAsc()`, `orderByTotalMinorDesc()`, `groupByTotalMinor()`.
- Group/count: `groupByTotalMinor()`, `groupByTotalMinorAs(alias)`, `groupByTotalMinorWithFunction(alias, function)`, `countTotalMinor()` and `countTotalMinorAs(alias)`.
- Scalar aggregate: `sumTotalMinor()` uses alias `"sum_total_minor"`; `sumTotalMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgTotalMinor()` uses alias `"avg_total_minor"`; `avgTotalMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minTotalMinor()` uses alias `"min_total_minor"`; `minTotalMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxTotalMinor()` uses alias `"max_total_minor"`; `maxTotalMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationTotalMinor()` and `standardDeviationTotalMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationTotalMinor()` and `squareRootOfPopulationStandardDeviationTotalMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceTotalMinor()` and `sampleVarianceTotalMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceTotalMinor()` and `samplePopulationVarianceTotalMinorAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [sales_order.total_minor](assist/sales_order/fields/total_minor.md).

- Model: `costMinor()` / `updateCostMinor(const std::int64_t&)`; changed `changedCostMinor()`; evaluation `evalCostMinor()`; expression `getCostMinor()`.
- Scalar predicates: `withCostMinorIs`, `withCostMinorIsNot`, `withCostMinorGreaterThan`, `withCostMinorGreaterThanOrEqualTo`, `withCostMinorLessThan`, `withCostMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withCostMinorBetween(lower, upper)`, `withCostMinorIn(std::span<const std::int64_t>)`, `withCostMinorNotIn(std::span<const std::int64_t>)`, `withCostMinorIsNull()`, `withCostMinorIsNotNull()`.
- Projection/order/group: `selectCostMinor()`, `orderByCostMinorAsc()`, `orderByCostMinorDesc()`, `groupByCostMinor()`.
- Group/count: `groupByCostMinor()`, `groupByCostMinorAs(alias)`, `groupByCostMinorWithFunction(alias, function)`, `countCostMinor()` and `countCostMinorAs(alias)`.
- Scalar aggregate: `sumCostMinor()` uses alias `"sum_cost_minor"`; `sumCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCostMinor()` uses alias `"avg_cost_minor"`; `avgCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCostMinor()` uses alias `"min_cost_minor"`; `minCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCostMinor()` uses alias `"max_cost_minor"`; `maxCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationCostMinor()` and `standardDeviationCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationCostMinor()` and `squareRootOfPopulationStandardDeviationCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceCostMinor()` and `sampleVarianceCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceCostMinor()` and `samplePopulationVarianceCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [sales_order.cost_minor](assist/sales_order/fields/cost_minor.md).

- Model: `createTime()`; Managed by the generated runtime. Changed `changedCreateTime()`; evaluation `evalCreateTime()`; expression `getCreateTime()`.
- Scalar predicates: `withCreateTimeIs`, `withCreateTimeIsNot`, `withCreateTimeGreaterThan`, `withCreateTimeGreaterThanOrEqualTo`, `withCreateTimeLessThan`, `withCreateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withCreateTimeBetween(lower, upper)`, `withCreateTimeIn(std::span<const Timestamp>)`, `withCreateTimeNotIn(std::span<const Timestamp>)`, `withCreateTimeIsNull()`, `withCreateTimeIsNotNull()`.
- Projection/order/group: `selectCreateTime()`, `orderByCreateTimeAsc()`, `orderByCreateTimeDesc()`, `groupByCreateTime()`.
- Group/count: `groupByCreateTime()`, `groupByCreateTimeAs(alias)`, `groupByCreateTimeWithFunction(alias, function)`, `countCreateTime()` and `countCreateTimeAs(alias)`.
- Scalar aggregate: `sumCreateTime()` uses alias `"sum_create_time"`; `sumCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreateTime()` uses alias `"avg_create_time"`; `avgCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreateTime()` uses alias `"min_create_time"`; `minCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreateTime()` uses alias `"max_create_time"`; `maxCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_order.create_time](assist/sales_order/fields/create_time.md).

- Model: `updateTime()`; Managed by the generated runtime. Changed `changedUpdateTime()`; evaluation `evalUpdateTime()`; expression `getUpdateTime()`.
- Scalar predicates: `withUpdateTimeIs`, `withUpdateTimeIsNot`, `withUpdateTimeGreaterThan`, `withUpdateTimeGreaterThanOrEqualTo`, `withUpdateTimeLessThan`, `withUpdateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withUpdateTimeBetween(lower, upper)`, `withUpdateTimeIn(std::span<const Timestamp>)`, `withUpdateTimeNotIn(std::span<const Timestamp>)`, `withUpdateTimeIsNull()`, `withUpdateTimeIsNotNull()`.
- Projection/order/group: `selectUpdateTime()`, `orderByUpdateTimeAsc()`, `orderByUpdateTimeDesc()`, `groupByUpdateTime()`.
- Group/count: `groupByUpdateTime()`, `groupByUpdateTimeAs(alias)`, `groupByUpdateTimeWithFunction(alias, function)`, `countUpdateTime()` and `countUpdateTimeAs(alias)`.
- Scalar aggregate: `sumUpdateTime()` uses alias `"sum_update_time"`; `sumUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUpdateTime()` uses alias `"avg_update_time"`; `avgUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUpdateTime()` uses alias `"min_update_time"`; `minUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUpdateTime()` uses alias `"max_update_time"`; `maxUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_order.update_time](assist/sales_order/fields/update_time.md).

- Model: `version()`; Managed by the generated runtime. Changed `changedVersion()`; evaluation `evalVersion()`; expression `getVersion()`.
- Scalar predicates: `withVersionIs`, `withVersionIsNot`, `withVersionGreaterThan`, `withVersionGreaterThanOrEqualTo`, `withVersionLessThan`, `withVersionLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withVersionBetween(lower, upper)`, `withVersionIn(std::span<const std::int64_t>)`, `withVersionNotIn(std::span<const std::int64_t>)`, `withVersionIsNull()`, `withVersionIsNotNull()`.
- Projection/order/group: `selectVersion()`, `orderByVersionAsc()`, `orderByVersionDesc()`, `groupByVersion()`.
- Group/count: `groupByVersion()`, `groupByVersionAs(alias)`, `groupByVersionWithFunction(alias, function)`, `countVersion()` and `countVersionAs(alias)`.
- Scalar aggregate: `sumVersion()` uses alias `"sum_version"`; `sumVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgVersion()` uses alias `"avg_version"`; `avgVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minVersion()` uses alias `"min_version"`; `minVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxVersion()` uses alias `"max_version"`; `maxVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_order.version](assist/sales_order/fields/version.md).

- Model relation evaluation: `evalRetailStore()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalMemberAccount()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalSalesChannel()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalOrderStatus()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalSalesLineList()`; query view handle: `salesLineListHandle()`.
- Reverse relation: `salesLineList()` returns SmartList<SalesLine>&; query `selectSalesLineList()`, `selectSalesLineListWith(SalesLineRequest<P>)`, `withSalesLineList(SalesLineRequest<P>)`; expression `getSalesLineList()`.
Field Assist: [sales_order.sales_line_list](assist/sales_order/fields/sales_line_list.md).

## SalesLine
Progressive workflows: [Write](assist/sales_line/write.md), [Query](assist/sales_line/query.md), [List page](assist/sales_line/list_page.md), [Stream](assist/sales_line/stream.md), [E reads](assist/sales_line/expression.md).

Entries: `Q.salesLines()` and `Q.salesLinesMinimal()`. Evaluation: `E::salesLine(entity)`.

Live roll-up: `source.rollUpTo...()` creates and returns the declared parent request; `source.rollUpTo...With(parent)` returns that parent's result type. Both source and parent must be unpurposed. Pass `std::move(parent)` to transfer its live publication identity; an ordinary value copy freezes its current selection. QuerySelection, SelectQuery and requests for a different model are not roll-up inputs. Later parent modifiers remain visible to the linked source, including nested roll-ups. Execution resolves live targets when first polled, not when an unpolled operation is created. All inputs retain checked Context and allocation-domain requirements; cross-domain retention requires an explicit destination copy.
Matching and scalar relation statistics: with...Matching/without...Matching and field-statistic ...As methods accept unpurposed generated requests, QuerySelection or SelectQuery values. Matching embeds the bare query but retains complete filter metadata; its descriptor always comes from the declared relationship target. Field statistics materialize the selection before adding the aggregate, preserving the original fresh-selection options boundary. SQLite errors for unsupported statistical functions remain errors. Generated multi-step modifiers publish their complete operation metadata together after successful completion.
Relation analysis inputs: facetBy...As/AsWithOptions, groupBy...With/WithDetailsFrom, count...With, statsFrom.../As and reverse groupBy...WithDetails accept unpurposed generated requests, QuerySelection and SelectQuery values. Capture preserves complete selection metadata and snapshots without executing a child executor. Requests must share the checked Context binding; all inputs require the destination allocation domain or an explicit destination copy, including User-to-Global capture. Facet children need a nonblank comment at execution. Matching, roll-up and field-statistic methods retain separate conversion contracts.
Relation selection: `select...With(child)` accepts unpurposed requests from the same or another generated domain, or explicit QuerySelection/SelectQuery values. The runtime captures the materialized selection, including its options, without invoking a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Value inputs are kernel borrows and must remain alive through capture. Target-specific request overloads delegate to the same runtime capture and lifetime checks.
Child enhancement: `enhanceChild(child)` accepts an unpurposed request from the same or another generated domain, or explicit QuerySelection/SelectQuery values. It snapshots the complete selection and options without executing a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Ordinary wrapper captures preserve binding checks; explicit core values follow the kernel borrow contract.
Inheritance/query metadata: `matchTypes(types)` accepts Value spans and constrained input ranges, snapshots values into the bound Context and consumes single-pass ranges once. `withTypeGroup()`, `enhanceChild(request)`, `enhanceChildrenIfNeeded()` and `Q.salesLinesWithChildren()`. The with-children entry clears slicing, includes self fields and descendants, and does not apply the default live-version filter.

Entity helpers: `SalesLine::withId(user_context, id)` constructs a U64 Value in the explicit UserContext domain. `isLoaded(field)` reads scalar/relation availability; `setLoadState(state)` copies into the model's allocation domain and validates its indexed layout before replacement. An incompatible layout throws and preserves the old state; changing availability does not change field values or stage mutations.

Readonly runtime identity: `runtimeType()` reports the admitted next subtype or this model's static identity. A parent query still returns its declared C++ model; this hint does not select another repository, Checker or mutation owner. `Type` is validated before native fields and is omitted from ordinary dynamic properties and mutation values. Only the native view and its declared direct children are accepted; a deeper descendant is not a direct view. Missing/ordinary NULL retains no hint; wrong types and unknown names fail explicitly. JSON presentation retains an installed hint. Copies and shared-graph attachment preserve the loaded view; Context lifetime and explicit destination-copy requirements still apply.
General query: `withDeletedRows()`, `deletedRowsOnly()`, `appendSearchCriteria(expr)` and `filterProperty(left, FieldOperator, right)` preserve the source filter rules. `pageOffset(offset, size)`, `pageNumber(number, size)`, `pageDefault(number)`, `offsetOnly(offset)` and `top(size)` are available before/after purpose. Field `unselect...` methods preserve independent aliases; raw SQL methods follow the source explicit trusted-segment API and require application-controlled SQL.

Generic scalar criteria: the field's predicate prefix accepts `(FieldOperator, inputs)` where inputs is a range of values convertible to core Value. `create...Criteria(op, inputs)` is a const method on a bound request and returns `Ref<Expr>` in its allocation scope; append it with `appendSearchCriteria(criteria)` without another Context argument. Foreign UserContext IDs are rejected; use an explicit destination copy. Before/After and BetweenRange helpers retain source comparison and inclusive range semantics. These helpers are not generated for version, Boolean, object-reference or Business-ID fields where the original template omits them.

Scalar membership: source-supported `...In(inputs)` and `...NotIn(inputs)` accept input ranges whose elements convert to core Value, including arrays, vectors, spans and single-pass ranges. Values are copied into the bound request's allocator. Existing typed span overloads remain. The generic range overloads are omitted for Boolean, version, object-reference and Business-ID fields; Business-ID methods keep their distinct typed values. Neither route adds another Context argument.
Scalar comparisons: ordinary scalar Is/IsNot and non-ID ordered/Between methods also accept values constructible as core Value. Between can use independently typed lower/upper operands. Existing field-typed overloads remain, and the new overloads copy payloads into the bound allocator. Boolean/version/object-reference/Business-ID fields retain their separate contracts; unsupported values fail in constraints.
Text predicates: source-selected sound-like methods accept Value-constructible operands as well as text. Contains/start/end variants keep their text-only inputs. Generic sound-like overloads are omitted for large-text/password/Business-ID fields. Optional values are not implicitly converted to Value; use an explicit supported Value NULL or TypedNull when the intended criterion needs NULL. Numeric select...WithFunction helpers construct aggregate projections, and unselect removes the plain/raw field projection while preserving independent aliases and aggregates. SQLite rejects unsupported aggregate functions. SQLite rejects deferred GBK collation explicitly.
Current request state: `coreQuery()` returns an independent bare core snapshot; `query()` retains the integrated C++ representation. `queryOptions()` and `selection()` capture complete allocator-aware state. `std::move(request).intoQuery()` consumes the complete selection, applying options and child enhancements as in Rust 8.2.0. A consumed request rejects access. Destroy captured values before their Context closes, or explicitly deep-copy them into a destination scope; none of these operations extends Context lifetime or grants execution authority.
Relationship analysis: forward `groupBy...With(child)`, `groupBy...WithDetails()` and `groupBy...WithDetailsFrom(child)` use matching object queries. Forward/reverse `have...`, `haveNo...`, `with...Matching(child)` and `without...Matching(child)` preserve source membership semantics. Reverse collection `count...`, `count...As(alias)`, `count...With(alias, child)`, `statsFrom...As(alias, child)` and centrally named field aggregates attach results during executeForList/One/Page. executeForRows retains requested object grouping, relation aggregates, child enhancements and continuous aggregates through the shared row-enhancement runtime. Facets retain their separate execution contract.

Facet: `facetBySalesOrderAs(name, child)` defaults to all facets; `facetBySalesOrderAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Facet: `facetByStockItemAs(name, child)` defaults to all facets; `facetByStockItemAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Current aggregation: `groupBy`, `count`, `countAs`, typed field aggregates, `having`, `addAggregate` and selected-result ordering delegate to the shared runtime. SQLite implements the qualified standard-deviation, variance and bitwise kernels. Unsupported functions and deferred GBK collation fail explicitly. Read aggregate rows through `executeForRows(user_context)`; cache methods retain their source metadata and do not install an external cache integration.
Execution: `executeForCount(user_context)` returns an unsliced count; `executeForExists(user_context)` retains the query offset and limits to one compact row; `executeForFirst(user_context)` has the same first-or-empty contract as `executeForOne`. `executeForPage(user_context, offset, limit)` returns a typed list with total count. These methods require purpose and nonblank comment; only UserContext supplies runtime dependencies.

Typed JSON presentation: after `module(user_context).apply_to(user_context)`, decode with `user_context.decode_json_entity<SalesLine>(value)` or `user_context.decode_json_entities<SalesLine>(array)`. Both return Result and delegate to the shared installed-metadata runtime. Read back with `std::move(entity).into_json(user_context.memory_resource())`; nested loaded views preserve omitted fields, NULL and empty lists. Input cannot authorize a save or replace authoritative database loading. Persistent # fields and incoming runtime state are rejected.

Dynamic JSON: `filterWithJson(text)` applies model-aware self/foreign-key filters, dotted forward/reverse relation membership, `_orderBy`, `_start`, `_size`, `_pageSize` and `_page`. Read the [value and control rules](#dynamic-json-value-and-control-rules) before composing filters: array shape and first-element type select the operator, and unknown fields add no restriction.

Result adaptation: `returnType<Model>()` changes decoding and keeps the source query identity, projections and Context. `newEntity(user_context)` still creates SalesLine. Result fields require appropriate projections/enhancements; adaptation does not load fields or issue SQL.

Current creation: `newEntity(user_context)` reserves a typed identity before constructing and binding the new model mutation state. Allocation failure propagates before construction. The source model retains its declared ID namespace and Context graph. Creation does not save or authorize persistence.
Fix provenance: where a model declares Context-root, Business-ID or clock fixes, Fix evidence identifies the canonical model independently of descriptor overrides. The generated Checker passes that same model identity to Business-ID allocation. Context-root assignments remain owned by trusted Context/Checker setup.

Request result markers: `returnType<T>()` accepts a non-Entity marker for request construction, inspection and composition without allocating a T. All execution methods, including compact rows/count/exists, and `newEntity(user_context)` require an Entity result. Restore an Entity marker before purpose/execution; source identity, Context binding and explicit destination-copy rules remain unchanged.

- Model: `id()`; Managed by the generated runtime. Changed `changedId()`; evaluation `evalId()`; expression `getId()`.
- Scalar predicates: `withIdIs`, `withIdIsNot`, `withIdGreaterThan`, `withIdGreaterThanOrEqualTo`, `withIdLessThan`, `withIdLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withIdBetween(lower, upper)`, `withIdIn(std::span<const std::uint64_t>)`, `withIdNotIn(std::span<const std::uint64_t>)`, `withIdIsNull()`, `withIdIsNotNull()`.
- Projection/order/group: `selectId()`, `orderByIdAsc()`, `orderByIdDesc()`, `groupById()`.
- Group/count: `groupById()`, `groupByIdAs(alias)`, `groupByIdWithFunction(alias, function)`, `countId()` and `countIdAs(alias)`.
- Scalar aggregate: `sumId()` uses alias `"sum_id"`; `sumIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgId()` uses alias `"avg_id"`; `avgIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minId()` uses alias `"min_id"`; `minIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxId()` uses alias `"max_id"`; `maxIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_line.id](assist/sales_line/fields/id.md).

- Model: `salesOrderId()` / `updateSalesOrderId(const std::uint64_t&)`; changed `changedSalesOrderId()`; evaluation `evalSalesOrderId()`; expression `getSalesOrderId()`.
- Scalar predicates: `withSalesOrderIs`, `withSalesOrderIsNot`, `withSalesOrderGreaterThan`, `withSalesOrderGreaterThanOrEqualTo`, `withSalesOrderLessThan`, `withSalesOrderLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withSalesOrderBetween(lower, upper)`, `withSalesOrderIn(std::span<const std::uint64_t>)`, `withSalesOrderNotIn(std::span<const std::uint64_t>)`, `withSalesOrderIsNull()`, `withSalesOrderIsNotNull()`.
- Projection/order/group: `selectSalesOrderId()`, `orderBySalesOrderIdAsc()`, `orderBySalesOrderIdDesc()`, `groupBySalesOrder()`.
- Group/count: `groupBySalesOrder()`, `groupBySalesOrderAs(alias)`, `groupBySalesOrderWithFunction(alias, function)`, `countSalesOrder()` and `countSalesOrderAs(alias)`.
- Forward relation: `salesOrder()` returns const SalesOrder*, `updateSalesOrder(const SalesOrder&)`; query `selectSalesOrder()`, `selectSalesOrderWith(SalesOrderRequest<P>)`, `withSalesOrder(SalesOrderRequest<P>)`; expression `getSalesOrder()`.
Field Assist: [sales_line.sales_order](assist/sales_line/fields/sales_order.md).

- Model: `stockItemId()` / `updateStockItemId(const std::uint64_t&)`; changed `changedStockItemId()`; evaluation `evalStockItemId()`; expression `getStockItemId()`.
- Scalar predicates: `withStockItemIs`, `withStockItemIsNot`, `withStockItemGreaterThan`, `withStockItemGreaterThanOrEqualTo`, `withStockItemLessThan`, `withStockItemLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withStockItemBetween(lower, upper)`, `withStockItemIn(std::span<const std::uint64_t>)`, `withStockItemNotIn(std::span<const std::uint64_t>)`, `withStockItemIsNull()`, `withStockItemIsNotNull()`.
- Projection/order/group: `selectStockItemId()`, `orderByStockItemIdAsc()`, `orderByStockItemIdDesc()`, `groupByStockItem()`.
- Group/count: `groupByStockItem()`, `groupByStockItemAs(alias)`, `groupByStockItemWithFunction(alias, function)`, `countStockItem()` and `countStockItemAs(alias)`.
- Forward relation: `stockItem()` returns const StockItem*, `updateStockItem(const StockItem&)`; query `selectStockItem()`, `selectStockItemWith(StockItemRequest<P>)`, `withStockItem(StockItemRequest<P>)`; expression `getStockItem()`.
Field Assist: [sales_line.stock_item](assist/sales_line/fields/stock_item.md).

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
Field Assist: [sales_line.quantity](assist/sales_line/fields/quantity.md).

- Model: `unitPriceMinor()` / `updateUnitPriceMinor(const std::int64_t&)`; changed `changedUnitPriceMinor()`; evaluation `evalUnitPriceMinor()`; expression `getUnitPriceMinor()`.
- Scalar predicates: `withUnitPriceMinorIs`, `withUnitPriceMinorIsNot`, `withUnitPriceMinorGreaterThan`, `withUnitPriceMinorGreaterThanOrEqualTo`, `withUnitPriceMinorLessThan`, `withUnitPriceMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withUnitPriceMinorBetween(lower, upper)`, `withUnitPriceMinorIn(std::span<const std::int64_t>)`, `withUnitPriceMinorNotIn(std::span<const std::int64_t>)`, `withUnitPriceMinorIsNull()`, `withUnitPriceMinorIsNotNull()`.
- Projection/order/group: `selectUnitPriceMinor()`, `orderByUnitPriceMinorAsc()`, `orderByUnitPriceMinorDesc()`, `groupByUnitPriceMinor()`.
- Group/count: `groupByUnitPriceMinor()`, `groupByUnitPriceMinorAs(alias)`, `groupByUnitPriceMinorWithFunction(alias, function)`, `countUnitPriceMinor()` and `countUnitPriceMinorAs(alias)`.
- Scalar aggregate: `sumUnitPriceMinor()` uses alias `"sum_unit_price_minor"`; `sumUnitPriceMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUnitPriceMinor()` uses alias `"avg_unit_price_minor"`; `avgUnitPriceMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUnitPriceMinor()` uses alias `"min_unit_price_minor"`; `minUnitPriceMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUnitPriceMinor()` uses alias `"max_unit_price_minor"`; `maxUnitPriceMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationUnitPriceMinor()` and `standardDeviationUnitPriceMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationUnitPriceMinor()` and `squareRootOfPopulationStandardDeviationUnitPriceMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceUnitPriceMinor()` and `sampleVarianceUnitPriceMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceUnitPriceMinor()` and `samplePopulationVarianceUnitPriceMinorAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [sales_line.unit_price_minor](assist/sales_line/fields/unit_price_minor.md).

- Model: `discountMinor()` / `updateDiscountMinor(const std::int64_t&)`; changed `changedDiscountMinor()`; evaluation `evalDiscountMinor()`; expression `getDiscountMinor()`.
- Scalar predicates: `withDiscountMinorIs`, `withDiscountMinorIsNot`, `withDiscountMinorGreaterThan`, `withDiscountMinorGreaterThanOrEqualTo`, `withDiscountMinorLessThan`, `withDiscountMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withDiscountMinorBetween(lower, upper)`, `withDiscountMinorIn(std::span<const std::int64_t>)`, `withDiscountMinorNotIn(std::span<const std::int64_t>)`, `withDiscountMinorIsNull()`, `withDiscountMinorIsNotNull()`.
- Projection/order/group: `selectDiscountMinor()`, `orderByDiscountMinorAsc()`, `orderByDiscountMinorDesc()`, `groupByDiscountMinor()`.
- Group/count: `groupByDiscountMinor()`, `groupByDiscountMinorAs(alias)`, `groupByDiscountMinorWithFunction(alias, function)`, `countDiscountMinor()` and `countDiscountMinorAs(alias)`.
- Scalar aggregate: `sumDiscountMinor()` uses alias `"sum_discount_minor"`; `sumDiscountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgDiscountMinor()` uses alias `"avg_discount_minor"`; `avgDiscountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minDiscountMinor()` uses alias `"min_discount_minor"`; `minDiscountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxDiscountMinor()` uses alias `"max_discount_minor"`; `maxDiscountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationDiscountMinor()` and `standardDeviationDiscountMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationDiscountMinor()` and `squareRootOfPopulationStandardDeviationDiscountMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceDiscountMinor()` and `sampleVarianceDiscountMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceDiscountMinor()` and `samplePopulationVarianceDiscountMinorAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [sales_line.discount_minor](assist/sales_line/fields/discount_minor.md).

- Model: `lineAmountMinor()` / `updateLineAmountMinor(const std::int64_t&)`; changed `changedLineAmountMinor()`; evaluation `evalLineAmountMinor()`; expression `getLineAmountMinor()`.
- Scalar predicates: `withLineAmountMinorIs`, `withLineAmountMinorIsNot`, `withLineAmountMinorGreaterThan`, `withLineAmountMinorGreaterThanOrEqualTo`, `withLineAmountMinorLessThan`, `withLineAmountMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withLineAmountMinorBetween(lower, upper)`, `withLineAmountMinorIn(std::span<const std::int64_t>)`, `withLineAmountMinorNotIn(std::span<const std::int64_t>)`, `withLineAmountMinorIsNull()`, `withLineAmountMinorIsNotNull()`.
- Projection/order/group: `selectLineAmountMinor()`, `orderByLineAmountMinorAsc()`, `orderByLineAmountMinorDesc()`, `groupByLineAmountMinor()`.
- Group/count: `groupByLineAmountMinor()`, `groupByLineAmountMinorAs(alias)`, `groupByLineAmountMinorWithFunction(alias, function)`, `countLineAmountMinor()` and `countLineAmountMinorAs(alias)`.
- Scalar aggregate: `sumLineAmountMinor()` uses alias `"sum_line_amount_minor"`; `sumLineAmountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgLineAmountMinor()` uses alias `"avg_line_amount_minor"`; `avgLineAmountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minLineAmountMinor()` uses alias `"min_line_amount_minor"`; `minLineAmountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxLineAmountMinor()` uses alias `"max_line_amount_minor"`; `maxLineAmountMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationLineAmountMinor()` and `standardDeviationLineAmountMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationLineAmountMinor()` and `squareRootOfPopulationStandardDeviationLineAmountMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceLineAmountMinor()` and `sampleVarianceLineAmountMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceLineAmountMinor()` and `samplePopulationVarianceLineAmountMinorAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [sales_line.line_amount_minor](assist/sales_line/fields/line_amount_minor.md).

- Model: `unitCostMinor()` / `updateUnitCostMinor(const std::int64_t&)`; changed `changedUnitCostMinor()`; evaluation `evalUnitCostMinor()`; expression `getUnitCostMinor()`.
- Scalar predicates: `withUnitCostMinorIs`, `withUnitCostMinorIsNot`, `withUnitCostMinorGreaterThan`, `withUnitCostMinorGreaterThanOrEqualTo`, `withUnitCostMinorLessThan`, `withUnitCostMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withUnitCostMinorBetween(lower, upper)`, `withUnitCostMinorIn(std::span<const std::int64_t>)`, `withUnitCostMinorNotIn(std::span<const std::int64_t>)`, `withUnitCostMinorIsNull()`, `withUnitCostMinorIsNotNull()`.
- Projection/order/group: `selectUnitCostMinor()`, `orderByUnitCostMinorAsc()`, `orderByUnitCostMinorDesc()`, `groupByUnitCostMinor()`.
- Group/count: `groupByUnitCostMinor()`, `groupByUnitCostMinorAs(alias)`, `groupByUnitCostMinorWithFunction(alias, function)`, `countUnitCostMinor()` and `countUnitCostMinorAs(alias)`.
- Scalar aggregate: `sumUnitCostMinor()` uses alias `"sum_unit_cost_minor"`; `sumUnitCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUnitCostMinor()` uses alias `"avg_unit_cost_minor"`; `avgUnitCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUnitCostMinor()` uses alias `"min_unit_cost_minor"`; `minUnitCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUnitCostMinor()` uses alias `"max_unit_cost_minor"`; `maxUnitCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationUnitCostMinor()` and `standardDeviationUnitCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationUnitCostMinor()` and `squareRootOfPopulationStandardDeviationUnitCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceUnitCostMinor()` and `sampleVarianceUnitCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceUnitCostMinor()` and `samplePopulationVarianceUnitCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [sales_line.unit_cost_minor](assist/sales_line/fields/unit_cost_minor.md).

- Model: `createTime()`; Managed by the generated runtime. Changed `changedCreateTime()`; evaluation `evalCreateTime()`; expression `getCreateTime()`.
- Scalar predicates: `withCreateTimeIs`, `withCreateTimeIsNot`, `withCreateTimeGreaterThan`, `withCreateTimeGreaterThanOrEqualTo`, `withCreateTimeLessThan`, `withCreateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withCreateTimeBetween(lower, upper)`, `withCreateTimeIn(std::span<const Timestamp>)`, `withCreateTimeNotIn(std::span<const Timestamp>)`, `withCreateTimeIsNull()`, `withCreateTimeIsNotNull()`.
- Projection/order/group: `selectCreateTime()`, `orderByCreateTimeAsc()`, `orderByCreateTimeDesc()`, `groupByCreateTime()`.
- Group/count: `groupByCreateTime()`, `groupByCreateTimeAs(alias)`, `groupByCreateTimeWithFunction(alias, function)`, `countCreateTime()` and `countCreateTimeAs(alias)`.
- Scalar aggregate: `sumCreateTime()` uses alias `"sum_create_time"`; `sumCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreateTime()` uses alias `"avg_create_time"`; `avgCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreateTime()` uses alias `"min_create_time"`; `minCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreateTime()` uses alias `"max_create_time"`; `maxCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_line.create_time](assist/sales_line/fields/create_time.md).

- Model: `updateTime()`; Managed by the generated runtime. Changed `changedUpdateTime()`; evaluation `evalUpdateTime()`; expression `getUpdateTime()`.
- Scalar predicates: `withUpdateTimeIs`, `withUpdateTimeIsNot`, `withUpdateTimeGreaterThan`, `withUpdateTimeGreaterThanOrEqualTo`, `withUpdateTimeLessThan`, `withUpdateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withUpdateTimeBetween(lower, upper)`, `withUpdateTimeIn(std::span<const Timestamp>)`, `withUpdateTimeNotIn(std::span<const Timestamp>)`, `withUpdateTimeIsNull()`, `withUpdateTimeIsNotNull()`.
- Projection/order/group: `selectUpdateTime()`, `orderByUpdateTimeAsc()`, `orderByUpdateTimeDesc()`, `groupByUpdateTime()`.
- Group/count: `groupByUpdateTime()`, `groupByUpdateTimeAs(alias)`, `groupByUpdateTimeWithFunction(alias, function)`, `countUpdateTime()` and `countUpdateTimeAs(alias)`.
- Scalar aggregate: `sumUpdateTime()` uses alias `"sum_update_time"`; `sumUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUpdateTime()` uses alias `"avg_update_time"`; `avgUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUpdateTime()` uses alias `"min_update_time"`; `minUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUpdateTime()` uses alias `"max_update_time"`; `maxUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_line.update_time](assist/sales_line/fields/update_time.md).

- Model: `version()`; Managed by the generated runtime. Changed `changedVersion()`; evaluation `evalVersion()`; expression `getVersion()`.
- Scalar predicates: `withVersionIs`, `withVersionIsNot`, `withVersionGreaterThan`, `withVersionGreaterThanOrEqualTo`, `withVersionLessThan`, `withVersionLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withVersionBetween(lower, upper)`, `withVersionIn(std::span<const std::int64_t>)`, `withVersionNotIn(std::span<const std::int64_t>)`, `withVersionIsNull()`, `withVersionIsNotNull()`.
- Projection/order/group: `selectVersion()`, `orderByVersionAsc()`, `orderByVersionDesc()`, `groupByVersion()`.
- Group/count: `groupByVersion()`, `groupByVersionAs(alias)`, `groupByVersionWithFunction(alias, function)`, `countVersion()` and `countVersionAs(alias)`.
- Scalar aggregate: `sumVersion()` uses alias `"sum_version"`; `sumVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgVersion()` uses alias `"avg_version"`; `avgVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minVersion()` uses alias `"min_version"`; `minVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxVersion()` uses alias `"max_version"`; `maxVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [sales_line.version](assist/sales_line/fields/version.md).

- Model relation evaluation: `evalSalesOrder()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalStockItem()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalReturnCreditList()`; query view handle: `returnCreditListHandle()`.
- Reverse relation: `returnCreditList()` returns SmartList<ReturnCredit>&; query `selectReturnCreditList()`, `selectReturnCreditListWith(ReturnCreditRequest<P>)`, `withReturnCreditList(ReturnCreditRequest<P>)`; expression `getReturnCreditList()`.
Field Assist: [sales_line.return_credit_list](assist/sales_line/fields/return_credit_list.md).

## RefundStatus
Progressive workflows: [Write](assist/refund_status/write.md), [Query](assist/refund_status/query.md), [List page](assist/refund_status/list_page.md), [Stream](assist/refund_status/stream.md), [E reads](assist/refund_status/expression.md).

Entries: `Q.refundStatuses()` and `Q.refundStatusesMinimal()`. Evaluation: `E::refundStatus(entity)`.

Live roll-up: `source.rollUpTo...()` creates and returns the declared parent request; `source.rollUpTo...With(parent)` returns that parent's result type. Both source and parent must be unpurposed. Pass `std::move(parent)` to transfer its live publication identity; an ordinary value copy freezes its current selection. QuerySelection, SelectQuery and requests for a different model are not roll-up inputs. Later parent modifiers remain visible to the linked source, including nested roll-ups. Execution resolves live targets when first polled, not when an unpolled operation is created. All inputs retain checked Context and allocation-domain requirements; cross-domain retention requires an explicit destination copy.
Matching and scalar relation statistics: with...Matching/without...Matching and field-statistic ...As methods accept unpurposed generated requests, QuerySelection or SelectQuery values. Matching embeds the bare query but retains complete filter metadata; its descriptor always comes from the declared relationship target. Field statistics materialize the selection before adding the aggregate, preserving the original fresh-selection options boundary. SQLite errors for unsupported statistical functions remain errors. Generated multi-step modifiers publish their complete operation metadata together after successful completion.
Relation analysis inputs: facetBy...As/AsWithOptions, groupBy...With/WithDetailsFrom, count...With, statsFrom.../As and reverse groupBy...WithDetails accept unpurposed generated requests, QuerySelection and SelectQuery values. Capture preserves complete selection metadata and snapshots without executing a child executor. Requests must share the checked Context binding; all inputs require the destination allocation domain or an explicit destination copy, including User-to-Global capture. Facet children need a nonblank comment at execution. Matching, roll-up and field-statistic methods retain separate conversion contracts.
Relation selection: `select...With(child)` accepts unpurposed requests from the same or another generated domain, or explicit QuerySelection/SelectQuery values. The runtime captures the materialized selection, including its options, without invoking a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Value inputs are kernel borrows and must remain alive through capture. Target-specific request overloads delegate to the same runtime capture and lifetime checks.
Child enhancement: `enhanceChild(child)` accepts an unpurposed request from the same or another generated domain, or explicit QuerySelection/SelectQuery values. It snapshots the complete selection and options without executing a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Ordinary wrapper captures preserve binding checks; explicit core values follow the kernel borrow contract.
Inheritance/query metadata: `matchTypes(types)` accepts Value spans and constrained input ranges, snapshots values into the bound Context and consumes single-pass ranges once. `withTypeGroup()`, `enhanceChild(request)`, `enhanceChildrenIfNeeded()` and `Q.refundStatusesWithChildren()`. The with-children entry clears slicing, includes self fields and descendants, and does not apply the default live-version filter.

Entity helpers: `RefundStatus::withId(user_context, id)` constructs a U64 Value in the explicit UserContext domain. `isLoaded(field)` reads scalar/relation availability; `setLoadState(state)` copies into the model's allocation domain and validates its indexed layout before replacement. An incompatible layout throws and preserves the old state; changing availability does not change field values or stage mutations.

Readonly runtime identity: `runtimeType()` reports the admitted next subtype or this model's static identity. A parent query still returns its declared C++ model; this hint does not select another repository, Checker or mutation owner. `Type` is validated before native fields and is omitted from ordinary dynamic properties and mutation values. Only the native view and its declared direct children are accepted; a deeper descendant is not a direct view. Missing/ordinary NULL retains no hint; wrong types and unknown names fail explicitly. JSON presentation retains an installed hint. Copies and shared-graph attachment preserve the loaded view; Context lifetime and explicit destination-copy requirements still apply.
General query: `withDeletedRows()`, `deletedRowsOnly()`, `appendSearchCriteria(expr)` and `filterProperty(left, FieldOperator, right)` preserve the source filter rules. `pageOffset(offset, size)`, `pageNumber(number, size)`, `pageDefault(number)`, `offsetOnly(offset)` and `top(size)` are available before/after purpose. Field `unselect...` methods preserve independent aliases; raw SQL methods follow the source explicit trusted-segment API and require application-controlled SQL.

Generic scalar criteria: the field's predicate prefix accepts `(FieldOperator, inputs)` where inputs is a range of values convertible to core Value. `create...Criteria(op, inputs)` is a const method on a bound request and returns `Ref<Expr>` in its allocation scope; append it with `appendSearchCriteria(criteria)` without another Context argument. Foreign UserContext IDs are rejected; use an explicit destination copy. Before/After and BetweenRange helpers retain source comparison and inclusive range semantics. These helpers are not generated for version, Boolean, object-reference or Business-ID fields where the original template omits them.

Scalar membership: source-supported `...In(inputs)` and `...NotIn(inputs)` accept input ranges whose elements convert to core Value, including arrays, vectors, spans and single-pass ranges. Values are copied into the bound request's allocator. Existing typed span overloads remain. The generic range overloads are omitted for Boolean, version, object-reference and Business-ID fields; Business-ID methods keep their distinct typed values. Neither route adds another Context argument.
Scalar comparisons: ordinary scalar Is/IsNot and non-ID ordered/Between methods also accept values constructible as core Value. Between can use independently typed lower/upper operands. Existing field-typed overloads remain, and the new overloads copy payloads into the bound allocator. Boolean/version/object-reference/Business-ID fields retain their separate contracts; unsupported values fail in constraints.
Text predicates: source-selected sound-like methods accept Value-constructible operands as well as text. Contains/start/end variants keep their text-only inputs. Generic sound-like overloads are omitted for large-text/password/Business-ID fields. Optional values are not implicitly converted to Value; use an explicit supported Value NULL or TypedNull when the intended criterion needs NULL. Numeric select...WithFunction helpers construct aggregate projections, and unselect removes the plain/raw field projection while preserving independent aliases and aggregates. SQLite rejects unsupported aggregate functions. SQLite rejects deferred GBK collation explicitly.
Current request state: `coreQuery()` returns an independent bare core snapshot; `query()` retains the integrated C++ representation. `queryOptions()` and `selection()` capture complete allocator-aware state. `std::move(request).intoQuery()` consumes the complete selection, applying options and child enhancements as in Rust 8.2.0. A consumed request rejects access. Destroy captured values before their Context closes, or explicitly deep-copy them into a destination scope; none of these operations extends Context lifetime or grants execution authority.
Relationship analysis: forward `groupBy...With(child)`, `groupBy...WithDetails()` and `groupBy...WithDetailsFrom(child)` use matching object queries. Forward/reverse `have...`, `haveNo...`, `with...Matching(child)` and `without...Matching(child)` preserve source membership semantics. Reverse collection `count...`, `count...As(alias)`, `count...With(alias, child)`, `statsFrom...As(alias, child)` and centrally named field aggregates attach results during executeForList/One/Page. executeForRows retains requested object grouping, relation aggregates, child enhancements and continuous aggregates through the shared row-enhancement runtime. Facets retain their separate execution contract.

Facet: `facetByRetailGroupAs(name, child)` defaults to all facets; `facetByRetailGroupAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Current aggregation: `groupBy`, `count`, `countAs`, typed field aggregates, `having`, `addAggregate` and selected-result ordering delegate to the shared runtime. SQLite implements the qualified standard-deviation, variance and bitwise kernels. Unsupported functions and deferred GBK collation fail explicitly. Read aggregate rows through `executeForRows(user_context)`; cache methods retain their source metadata and do not install an external cache integration.
Execution: `executeForCount(user_context)` returns an unsliced count; `executeForExists(user_context)` retains the query offset and limits to one compact row; `executeForFirst(user_context)` has the same first-or-empty contract as `executeForOne`. `executeForPage(user_context, offset, limit)` returns a typed list with total count. These methods require purpose and nonblank comment; only UserContext supplies runtime dependencies.

Typed JSON presentation: after `module(user_context).apply_to(user_context)`, decode with `user_context.decode_json_entity<RefundStatus>(value)` or `user_context.decode_json_entities<RefundStatus>(array)`. Both return Result and delegate to the shared installed-metadata runtime. Read back with `std::move(entity).into_json(user_context.memory_resource())`; nested loaded views preserve omitted fields, NULL and empty lists. Input cannot authorize a save or replace authoritative database loading. Persistent # fields and incoming runtime state are rejected.

Dynamic JSON: `filterWithJson(text)` applies model-aware self/foreign-key filters, dotted forward/reverse relation membership, `_orderBy`, `_start`, `_size`, `_pageSize` and `_page`. Read the [value and control rules](#dynamic-json-value-and-control-rules) before composing filters: array shape and first-element type select the operator, and unknown fields add no restriction.

Result adaptation: `returnType<Model>()` changes decoding and keeps the source query identity, projections and Context. `newEntity(user_context)` still creates RefundStatus. Result fields require appropriate projections/enhancements; adaptation does not load fields or issue SQL.

Current creation: `newEntity(user_context)` reserves a typed identity before constructing and binding the new model mutation state. Allocation failure propagates before construction. The source model retains its declared ID namespace and Context graph. Creation does not save or authorize persistence.
Fix provenance: where a model declares Context-root, Business-ID or clock fixes, Fix evidence identifies the canonical model independently of descriptor overrides. The generated Checker passes that same model identity to Business-ID allocation. Context-root assignments remain owned by trusted Context/Checker setup.

Request result markers: `returnType<T>()` accepts a non-Entity marker for request construction, inspection and composition without allocating a T. All execution methods, including compact rows/count/exists, and `newEntity(user_context)` require an Entity result. Restore an Entity marker before purpose/execution; source identity, Context binding and explicit destination-copy rules remain unchanged.

- Model: `retailGroupId()`; Managed by model seed reconciliation. Changed `changedRetailGroupId()`; evaluation `evalRetailGroupId()`; expression `getRetailGroupId()`.
- Scalar predicates: `withRetailGroupIs`, `withRetailGroupIsNot`, `withRetailGroupGreaterThan`, `withRetailGroupGreaterThanOrEqualTo`, `withRetailGroupLessThan`, `withRetailGroupLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withRetailGroupBetween(lower, upper)`, `withRetailGroupIn(std::span<const std::uint64_t>)`, `withRetailGroupNotIn(std::span<const std::uint64_t>)`, `withRetailGroupIsNull()`, `withRetailGroupIsNotNull()`.
- Projection/order/group: `selectRetailGroupId()`, `orderByRetailGroupIdAsc()`, `orderByRetailGroupIdDesc()`, `groupByRetailGroup()`.
- Group/count: `groupByRetailGroup()`, `groupByRetailGroupAs(alias)`, `groupByRetailGroupWithFunction(alias, function)`, `countRetailGroup()` and `countRetailGroupAs(alias)`.
- Forward relation: `retailGroup()` returns const RetailGroup*, `updateRetailGroup(const RetailGroup&)`; query `selectRetailGroup()`, `selectRetailGroupWith(RetailGroupRequest<P>)`, `withRetailGroup(RetailGroupRequest<P>)`; expression `getRetailGroup()`.
Field Assist: [refund_status.retail_group](assist/refund_status/fields/retail_group.md).

- Model: `id()`; Managed by model seed reconciliation. Changed `changedId()`; evaluation `evalId()`; expression `getId()`.
- Candidate filters: `withIdIsValue1001()` and `withIdIsNotValue1001()`; exact value `1001`.
- Candidate filters: `withIdIsValue1002()` and `withIdIsNotValue1002()`; exact value `1002`.
- Candidate filters: `withIdIsValue1003()` and `withIdIsNotValue1003()`; exact value `1003`.
- Scalar predicates: `withIdIs`, `withIdIsNot`, `withIdGreaterThan`, `withIdGreaterThanOrEqualTo`, `withIdLessThan`, `withIdLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withIdBetween(lower, upper)`, `withIdIn(std::span<const std::uint64_t>)`, `withIdNotIn(std::span<const std::uint64_t>)`, `withIdIsNull()`, `withIdIsNotNull()`.
- Projection/order/group: `selectId()`, `orderByIdAsc()`, `orderByIdDesc()`, `groupById()`.
- Group/count: `groupById()`, `groupByIdAs(alias)`, `groupByIdWithFunction(alias, function)`, `countId()` and `countIdAs(alias)`.
- Scalar aggregate: `sumId()` uses alias `"sum_id"`; `sumIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgId()` uses alias `"avg_id"`; `avgIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minId()` uses alias `"min_id"`; `minIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxId()` uses alias `"max_id"`; `maxIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [refund_status.id](assist/refund_status/fields/id.md).

- Model: `name()`; Managed by model seed reconciliation. Changed `changedName()`; evaluation `evalName()`; expression `getName()`.
- Candidate filters: `withNameIsRequested()` and `withNameIsNotRequested()`; exact value `Requested`.
- Candidate filters: `withNameIsSettled()` and `withNameIsNotSettled()`; exact value `Settled`.
- Candidate filters: `withNameIsRejected()` and `withNameIsNotRejected()`; exact value `Rejected`.
- Scalar predicates: `withNameIs`, `withNameIsNot`, `withNameGreaterThan`, `withNameGreaterThanOrEqualTo`, `withNameLessThan`, `withNameLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withNameBetween(lower, upper)`, `withNameIn(std::span<const String>)`, `withNameNotIn(std::span<const String>)`, `withNameIsNull()`, `withNameIsNotNull()`.
- Projection/order/group: `selectName()`, `orderByNameAsc()`, `orderByNameDesc()`, `groupByName()`.
- Group/count: `groupByName()`, `groupByNameAs(alias)`, `groupByNameWithFunction(alias, function)`, `countName()` and `countNameAs(alias)`.
- Scalar aggregate: `sumName()` uses alias `"sum_name"`; `sumNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgName()` uses alias `"avg_name"`; `avgNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minName()` uses alias `"min_name"`; `minNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxName()` uses alias `"max_name"`; `maxNameAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withNameContaining(text)`, `withNameStartingWith(text)`, `withNameEndingWith(text)`.
Field Assist: [refund_status.name](assist/refund_status/fields/name.md).

- Model: `code()`; Managed by model seed reconciliation. Changed `changedCode()`; evaluation `evalCode()`; expression `getCode()`.
- Candidate filters: `withCodeIsRequesteD()` and `withCodeIsNotRequesteD()`; exact value `REQUESTED`.
- Candidate filters: `withCodeIsSettleD()` and `withCodeIsNotSettleD()`; exact value `SETTLED`.
- Candidate filters: `withCodeIsRejecteD()` and `withCodeIsNotRejecteD()`; exact value `REJECTED`.
- Scalar predicates: `withCodeIs`, `withCodeIsNot`, `withCodeGreaterThan`, `withCodeGreaterThanOrEqualTo`, `withCodeLessThan`, `withCodeLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withCodeBetween(lower, upper)`, `withCodeIn(std::span<const String>)`, `withCodeNotIn(std::span<const String>)`, `withCodeIsNull()`, `withCodeIsNotNull()`.
- Projection/order/group: `selectCode()`, `orderByCodeAsc()`, `orderByCodeDesc()`, `groupByCode()`.
- Group/count: `groupByCode()`, `groupByCodeAs(alias)`, `groupByCodeWithFunction(alias, function)`, `countCode()` and `countCodeAs(alias)`.
- Scalar aggregate: `sumCode()` uses alias `"sum_code"`; `sumCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCode()` uses alias `"avg_code"`; `avgCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCode()` uses alias `"min_code"`; `minCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCode()` uses alias `"max_code"`; `maxCodeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withCodeContaining(text)`, `withCodeStartingWith(text)`, `withCodeEndingWith(text)`.
Field Assist: [refund_status.code](assist/refund_status/fields/code.md).

- Model: `color()`; Managed by model seed reconciliation. Changed `changedColor()`; evaluation `evalColor()`; expression `getColor()`.
- Candidate filters: `withColorIsValue687386()` and `withColorIsNotValue687386()`; exact value `#687386`.
- Candidate filters: `withColorIsValue11744E()` and `withColorIsNotValue11744E()`; exact value `#11744E`.
- Candidate filters: `withColorIsA04b36()` and `withColorIsNotA04b36()`; exact value `#A04B36`.
- Scalar predicates: `withColorIs`, `withColorIsNot`, `withColorGreaterThan`, `withColorGreaterThanOrEqualTo`, `withColorLessThan`, `withColorLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withColorBetween(lower, upper)`, `withColorIn(std::span<const String>)`, `withColorNotIn(std::span<const String>)`, `withColorIsNull()`, `withColorIsNotNull()`.
- Projection/order/group: `selectColor()`, `orderByColorAsc()`, `orderByColorDesc()`, `groupByColor()`.
- Group/count: `groupByColor()`, `groupByColorAs(alias)`, `groupByColorWithFunction(alias, function)`, `countColor()` and `countColorAs(alias)`.
- Scalar aggregate: `sumColor()` uses alias `"sum_color"`; `sumColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgColor()` uses alias `"avg_color"`; `avgColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minColor()` uses alias `"min_color"`; `minColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxColor()` uses alias `"max_color"`; `maxColorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withColorContaining(text)`, `withColorStartingWith(text)`, `withColorEndingWith(text)`.
Field Assist: [refund_status.color](assist/refund_status/fields/color.md).

- Model: `displayOrder()`; Managed by model seed reconciliation. Changed `changedDisplayOrder()`; evaluation `evalDisplayOrder()`; expression `getDisplayOrder()`.
- Candidate filters: `withDisplayOrderIsValue1()` and `withDisplayOrderIsNotValue1()`; exact value `1`.
- Candidate filters: `withDisplayOrderIsValue2()` and `withDisplayOrderIsNotValue2()`; exact value `2`.
- Candidate filters: `withDisplayOrderIsValue3()` and `withDisplayOrderIsNotValue3()`; exact value `3`.
- Scalar predicates: `withDisplayOrderIs`, `withDisplayOrderIsNot`, `withDisplayOrderGreaterThan`, `withDisplayOrderGreaterThanOrEqualTo`, `withDisplayOrderLessThan`, `withDisplayOrderLessThanOrEqualTo`. Arguments: `const Decimal&`.
- Range/set/null predicates: `withDisplayOrderBetween(lower, upper)`, `withDisplayOrderIn(std::span<const Decimal>)`, `withDisplayOrderNotIn(std::span<const Decimal>)`, `withDisplayOrderIsNull()`, `withDisplayOrderIsNotNull()`.
- Projection/order/group: `selectDisplayOrder()`, `orderByDisplayOrderAsc()`, `orderByDisplayOrderDesc()`, `groupByDisplayOrder()`.
- Group/count: `groupByDisplayOrder()`, `groupByDisplayOrderAs(alias)`, `groupByDisplayOrderWithFunction(alias, function)`, `countDisplayOrder()` and `countDisplayOrderAs(alias)`.
- Scalar aggregate: `sumDisplayOrder()` uses alias `"sum_display_order"`; `sumDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgDisplayOrder()` uses alias `"avg_display_order"`; `avgDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minDisplayOrder()` uses alias `"min_display_order"`; `minDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxDisplayOrder()` uses alias `"max_display_order"`; `maxDisplayOrderAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationDisplayOrder()` and `standardDeviationDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationDisplayOrder()` and `squareRootOfPopulationStandardDeviationDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceDisplayOrder()` and `sampleVarianceDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceDisplayOrder()` and `samplePopulationVarianceDisplayOrderAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [refund_status.display_order](assist/refund_status/fields/display_order.md).

- Model: `progress()`; Managed by model seed reconciliation. Changed `changedProgress()`; evaluation `evalProgress()`; expression `getProgress()`.
- Candidate filters: `withProgressIsValue0()` and `withProgressIsNotValue0()`; exact value `0`.
- Candidate filters: `withProgressIsValue100()` and `withProgressIsNotValue100()`; exact value `100`.
- Scalar predicates: `withProgressIs`, `withProgressIsNot`, `withProgressGreaterThan`, `withProgressGreaterThanOrEqualTo`, `withProgressLessThan`, `withProgressLessThanOrEqualTo`. Arguments: `const Decimal&`.
- Range/set/null predicates: `withProgressBetween(lower, upper)`, `withProgressIn(std::span<const Decimal>)`, `withProgressNotIn(std::span<const Decimal>)`, `withProgressIsNull()`, `withProgressIsNotNull()`.
- Projection/order/group: `selectProgress()`, `orderByProgressAsc()`, `orderByProgressDesc()`, `groupByProgress()`.
- Group/count: `groupByProgress()`, `groupByProgressAs(alias)`, `groupByProgressWithFunction(alias, function)`, `countProgress()` and `countProgressAs(alias)`.
- Scalar aggregate: `sumProgress()` uses alias `"sum_progress"`; `sumProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgProgress()` uses alias `"avg_progress"`; `avgProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minProgress()` uses alias `"min_progress"`; `minProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxProgress()` uses alias `"max_progress"`; `maxProgressAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationProgress()` and `standardDeviationProgressAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationProgress()` and `squareRootOfPopulationStandardDeviationProgressAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceProgress()` and `sampleVarianceProgressAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceProgress()` and `samplePopulationVarianceProgressAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [refund_status.progress](assist/refund_status/fields/progress.md).

- Model: `version()`; Managed by model seed reconciliation. Changed `changedVersion()`; evaluation `evalVersion()`; expression `getVersion()`.
- Scalar predicates: `withVersionIs`, `withVersionIsNot`, `withVersionGreaterThan`, `withVersionGreaterThanOrEqualTo`, `withVersionLessThan`, `withVersionLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withVersionBetween(lower, upper)`, `withVersionIn(std::span<const std::int64_t>)`, `withVersionNotIn(std::span<const std::int64_t>)`, `withVersionIsNull()`, `withVersionIsNotNull()`.
- Projection/order/group: `selectVersion()`, `orderByVersionAsc()`, `orderByVersionDesc()`, `groupByVersion()`.
- Group/count: `groupByVersion()`, `groupByVersionAs(alias)`, `groupByVersionWithFunction(alias, function)`, `countVersion()` and `countVersionAs(alias)`.
- Scalar aggregate: `sumVersion()` uses alias `"sum_version"`; `sumVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgVersion()` uses alias `"avg_version"`; `avgVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minVersion()` uses alias `"min_version"`; `minVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxVersion()` uses alias `"max_version"`; `maxVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [refund_status.version](assist/refund_status/fields/version.md).

- Model relation evaluation: `evalRetailGroup()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalReturnCreditList()`; query view handle: `returnCreditListHandle()`.
- Reverse relation: `returnCreditList()` returns SmartList<ReturnCredit>&; query `selectReturnCreditList()`, `selectReturnCreditListWith(ReturnCreditRequest<P>)`, `withReturnCreditList(ReturnCreditRequest<P>)`; expression `getReturnCreditList()`.
Field Assist: [refund_status.return_credit_list](assist/refund_status/fields/return_credit_list.md).

## ReturnCredit
Progressive workflows: [Write](assist/return_credit/write.md), [Query](assist/return_credit/query.md), [List page](assist/return_credit/list_page.md), [Stream](assist/return_credit/stream.md), [E reads](assist/return_credit/expression.md).

Entries: `Q.returnCredits()` and `Q.returnCreditsMinimal()`. Evaluation: `E::returnCredit(entity)`.

Live roll-up: `source.rollUpTo...()` creates and returns the declared parent request; `source.rollUpTo...With(parent)` returns that parent's result type. Both source and parent must be unpurposed. Pass `std::move(parent)` to transfer its live publication identity; an ordinary value copy freezes its current selection. QuerySelection, SelectQuery and requests for a different model are not roll-up inputs. Later parent modifiers remain visible to the linked source, including nested roll-ups. Execution resolves live targets when first polled, not when an unpolled operation is created. All inputs retain checked Context and allocation-domain requirements; cross-domain retention requires an explicit destination copy.
Matching and scalar relation statistics: with...Matching/without...Matching and field-statistic ...As methods accept unpurposed generated requests, QuerySelection or SelectQuery values. Matching embeds the bare query but retains complete filter metadata; its descriptor always comes from the declared relationship target. Field statistics materialize the selection before adding the aggregate, preserving the original fresh-selection options boundary. SQLite errors for unsupported statistical functions remain errors. Generated multi-step modifiers publish their complete operation metadata together after successful completion.
Relation analysis inputs: facetBy...As/AsWithOptions, groupBy...With/WithDetailsFrom, count...With, statsFrom.../As and reverse groupBy...WithDetails accept unpurposed generated requests, QuerySelection and SelectQuery values. Capture preserves complete selection metadata and snapshots without executing a child executor. Requests must share the checked Context binding; all inputs require the destination allocation domain or an explicit destination copy, including User-to-Global capture. Facet children need a nonblank comment at execution. Matching, roll-up and field-statistic methods retain separate conversion contracts.
Relation selection: `select...With(child)` accepts unpurposed requests from the same or another generated domain, or explicit QuerySelection/SelectQuery values. The runtime captures the materialized selection, including its options, without invoking a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Value inputs are kernel borrows and must remain alive through capture. Target-specific request overloads delegate to the same runtime capture and lifetime checks.
Child enhancement: `enhanceChild(child)` accepts an unpurposed request from the same or another generated domain, or explicit QuerySelection/SelectQuery values. It snapshots the complete selection and options without executing a child executor. Requests must share the checked Context binding; foreign values require an explicit destination copy. Ordinary wrapper captures preserve binding checks; explicit core values follow the kernel borrow contract.
Inheritance/query metadata: `matchTypes(types)` accepts Value spans and constrained input ranges, snapshots values into the bound Context and consumes single-pass ranges once. `withTypeGroup()`, `enhanceChild(request)`, `enhanceChildrenIfNeeded()` and `Q.returnCreditsWithChildren()`. The with-children entry clears slicing, includes self fields and descendants, and does not apply the default live-version filter.

Entity helpers: `ReturnCredit::withId(user_context, id)` constructs a U64 Value in the explicit UserContext domain. `isLoaded(field)` reads scalar/relation availability; `setLoadState(state)` copies into the model's allocation domain and validates its indexed layout before replacement. An incompatible layout throws and preserves the old state; changing availability does not change field values or stage mutations.

Readonly runtime identity: `runtimeType()` reports the admitted next subtype or this model's static identity. A parent query still returns its declared C++ model; this hint does not select another repository, Checker or mutation owner. `Type` is validated before native fields and is omitted from ordinary dynamic properties and mutation values. Only the native view and its declared direct children are accepted; a deeper descendant is not a direct view. Missing/ordinary NULL retains no hint; wrong types and unknown names fail explicitly. JSON presentation retains an installed hint. Copies and shared-graph attachment preserve the loaded view; Context lifetime and explicit destination-copy requirements still apply.
General query: `withDeletedRows()`, `deletedRowsOnly()`, `appendSearchCriteria(expr)` and `filterProperty(left, FieldOperator, right)` preserve the source filter rules. `pageOffset(offset, size)`, `pageNumber(number, size)`, `pageDefault(number)`, `offsetOnly(offset)` and `top(size)` are available before/after purpose. Field `unselect...` methods preserve independent aliases; raw SQL methods follow the source explicit trusted-segment API and require application-controlled SQL.

Generic scalar criteria: the field's predicate prefix accepts `(FieldOperator, inputs)` where inputs is a range of values convertible to core Value. `create...Criteria(op, inputs)` is a const method on a bound request and returns `Ref<Expr>` in its allocation scope; append it with `appendSearchCriteria(criteria)` without another Context argument. Foreign UserContext IDs are rejected; use an explicit destination copy. Before/After and BetweenRange helpers retain source comparison and inclusive range semantics. These helpers are not generated for version, Boolean, object-reference or Business-ID fields where the original template omits them.

Scalar membership: source-supported `...In(inputs)` and `...NotIn(inputs)` accept input ranges whose elements convert to core Value, including arrays, vectors, spans and single-pass ranges. Values are copied into the bound request's allocator. Existing typed span overloads remain. The generic range overloads are omitted for Boolean, version, object-reference and Business-ID fields; Business-ID methods keep their distinct typed values. Neither route adds another Context argument.
Scalar comparisons: ordinary scalar Is/IsNot and non-ID ordered/Between methods also accept values constructible as core Value. Between can use independently typed lower/upper operands. Existing field-typed overloads remain, and the new overloads copy payloads into the bound allocator. Boolean/version/object-reference/Business-ID fields retain their separate contracts; unsupported values fail in constraints.
Text predicates: source-selected sound-like methods accept Value-constructible operands as well as text. Contains/start/end variants keep their text-only inputs. Generic sound-like overloads are omitted for large-text/password/Business-ID fields. Optional values are not implicitly converted to Value; use an explicit supported Value NULL or TypedNull when the intended criterion needs NULL. Numeric select...WithFunction helpers construct aggregate projections, and unselect removes the plain/raw field projection while preserving independent aliases and aggregates. SQLite rejects unsupported aggregate functions. SQLite rejects deferred GBK collation explicitly.
Current request state: `coreQuery()` returns an independent bare core snapshot; `query()` retains the integrated C++ representation. `queryOptions()` and `selection()` capture complete allocator-aware state. `std::move(request).intoQuery()` consumes the complete selection, applying options and child enhancements as in Rust 8.2.0. A consumed request rejects access. Destroy captured values before their Context closes, or explicitly deep-copy them into a destination scope; none of these operations extends Context lifetime or grants execution authority.
Relationship analysis: forward `groupBy...With(child)`, `groupBy...WithDetails()` and `groupBy...WithDetailsFrom(child)` use matching object queries. Forward/reverse `have...`, `haveNo...`, `with...Matching(child)` and `without...Matching(child)` preserve source membership semantics. Reverse collection `count...`, `count...As(alias)`, `count...With(alias, child)`, `statsFrom...As(alias, child)` and centrally named field aggregates attach results during executeForList/One/Page. executeForRows retains requested object grouping, relation aggregates, child enhancements and continuous aggregates through the shared row-enhancement runtime. Facets retain their separate execution contract.

Facet: `facetBySalesLineAs(name, child)` defaults to all facets; `facetBySalesLineAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Facet: `facetByRefundStatusAs(name, child)` defaults to all facets; `facetByRefundStatusAsWithOptions(name, child, includeAll)` controls outer-query restriction. Matching child relation aggregates receive the outer predicate. Facets attach to list/page results; one executes them before returning the first entity. Rows/count/exists/stream do not execute them. Child facet metadata does not imply recursive generated facet execution.
Current aggregation: `groupBy`, `count`, `countAs`, typed field aggregates, `having`, `addAggregate` and selected-result ordering delegate to the shared runtime. SQLite implements the qualified standard-deviation, variance and bitwise kernels. Unsupported functions and deferred GBK collation fail explicitly. Read aggregate rows through `executeForRows(user_context)`; cache methods retain their source metadata and do not install an external cache integration.
Execution: `executeForCount(user_context)` returns an unsliced count; `executeForExists(user_context)` retains the query offset and limits to one compact row; `executeForFirst(user_context)` has the same first-or-empty contract as `executeForOne`. `executeForPage(user_context, offset, limit)` returns a typed list with total count. These methods require purpose and nonblank comment; only UserContext supplies runtime dependencies.

Typed JSON presentation: after `module(user_context).apply_to(user_context)`, decode with `user_context.decode_json_entity<ReturnCredit>(value)` or `user_context.decode_json_entities<ReturnCredit>(array)`. Both return Result and delegate to the shared installed-metadata runtime. Read back with `std::move(entity).into_json(user_context.memory_resource())`; nested loaded views preserve omitted fields, NULL and empty lists. Input cannot authorize a save or replace authoritative database loading. Persistent # fields and incoming runtime state are rejected.

Dynamic JSON: `filterWithJson(text)` applies model-aware self/foreign-key filters, dotted forward/reverse relation membership, `_orderBy`, `_start`, `_size`, `_pageSize` and `_page`. Read the [value and control rules](#dynamic-json-value-and-control-rules) before composing filters: array shape and first-element type select the operator, and unknown fields add no restriction.

Result adaptation: `returnType<Model>()` changes decoding and keeps the source query identity, projections and Context. `newEntity(user_context)` still creates ReturnCredit. Result fields require appropriate projections/enhancements; adaptation does not load fields or issue SQL.

Current creation: `newEntity(user_context)` reserves a typed identity before constructing and binding the new model mutation state. Allocation failure propagates before construction. The source model retains its declared ID namespace and Context graph. Creation does not save or authorize persistence.
Fix provenance: where a model declares Context-root, Business-ID or clock fixes, Fix evidence identifies the canonical model independently of descriptor overrides. The generated Checker passes that same model identity to Business-ID allocation. Context-root assignments remain owned by trusted Context/Checker setup.

Request result markers: `returnType<T>()` accepts a non-Entity marker for request construction, inspection and composition without allocating a T. All execution methods, including compact rows/count/exists, and `newEntity(user_context)` require an Entity result. Restore an Entity marker before purpose/execution; source identity, Context binding and explicit destination-copy rules remain unchanged.

- Model: `id()`; Managed by the generated runtime. Changed `changedId()`; evaluation `evalId()`; expression `getId()`.
- Scalar predicates: `withIdIs`, `withIdIsNot`, `withIdGreaterThan`, `withIdGreaterThanOrEqualTo`, `withIdLessThan`, `withIdLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withIdBetween(lower, upper)`, `withIdIn(std::span<const std::uint64_t>)`, `withIdNotIn(std::span<const std::uint64_t>)`, `withIdIsNull()`, `withIdIsNotNull()`.
- Projection/order/group: `selectId()`, `orderByIdAsc()`, `orderByIdDesc()`, `groupById()`.
- Group/count: `groupById()`, `groupByIdAs(alias)`, `groupByIdWithFunction(alias, function)`, `countId()` and `countIdAs(alias)`.
- Scalar aggregate: `sumId()` uses alias `"sum_id"`; `sumIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgId()` uses alias `"avg_id"`; `avgIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minId()` uses alias `"min_id"`; `minIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxId()` uses alias `"max_id"`; `maxIdAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [return_credit.id](assist/return_credit/fields/id.md).

- Model: `salesLineId()` / `updateSalesLineId(const std::uint64_t&)`; changed `changedSalesLineId()`; evaluation `evalSalesLineId()`; expression `getSalesLineId()`.
- Scalar predicates: `withSalesLineIs`, `withSalesLineIsNot`, `withSalesLineGreaterThan`, `withSalesLineGreaterThanOrEqualTo`, `withSalesLineLessThan`, `withSalesLineLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withSalesLineBetween(lower, upper)`, `withSalesLineIn(std::span<const std::uint64_t>)`, `withSalesLineNotIn(std::span<const std::uint64_t>)`, `withSalesLineIsNull()`, `withSalesLineIsNotNull()`.
- Projection/order/group: `selectSalesLineId()`, `orderBySalesLineIdAsc()`, `orderBySalesLineIdDesc()`, `groupBySalesLine()`.
- Group/count: `groupBySalesLine()`, `groupBySalesLineAs(alias)`, `groupBySalesLineWithFunction(alias, function)`, `countSalesLine()` and `countSalesLineAs(alias)`.
- Forward relation: `salesLine()` returns const SalesLine*, `updateSalesLine(const SalesLine&)`; query `selectSalesLine()`, `selectSalesLineWith(SalesLineRequest<P>)`, `withSalesLine(SalesLineRequest<P>)`; expression `getSalesLine()`.
Field Assist: [return_credit.sales_line](assist/return_credit/fields/sales_line.md).

- Model: `refundStatusId()`; constant ID assignment is internal; changed `changedRefundStatusId()`; evaluation `evalRefundStatusId()`; expression `getRefundStatusId()`.
- Candidate filters: `withRefundStatusIsRequested()` and `withRefundStatusIsNotRequested()`; exact value `1001`.
- Candidate model update: `updateRefundStatusToRequested()`; model and E check: `refundStatusIsRequested()`. E preserves NotLoaded and never performs SQL.
- Candidate filters: `withRefundStatusIsSettled()` and `withRefundStatusIsNotSettled()`; exact value `1002`.
- Candidate model update: `updateRefundStatusToSettled()`; model and E check: `refundStatusIsSettled()`. E preserves NotLoaded and never performs SQL.
- Candidate filters: `withRefundStatusIsRejected()` and `withRefundStatusIsNotRejected()`; exact value `1003`.
- Candidate model update: `updateRefundStatusToRejected()`; model and E check: `refundStatusIsRejected()`. E preserves NotLoaded and never performs SQL.
- Scalar predicates: `withRefundStatusIs`, `withRefundStatusIsNot`, `withRefundStatusGreaterThan`, `withRefundStatusGreaterThanOrEqualTo`, `withRefundStatusLessThan`, `withRefundStatusLessThanOrEqualTo`. Arguments: `const std::uint64_t&`.
- Range/set/null predicates: `withRefundStatusBetween(lower, upper)`, `withRefundStatusIn(std::span<const std::uint64_t>)`, `withRefundStatusNotIn(std::span<const std::uint64_t>)`, `withRefundStatusIsNull()`, `withRefundStatusIsNotNull()`.
- Projection/order/group: `selectRefundStatusId()`, `orderByRefundStatusIdAsc()`, `orderByRefundStatusIdDesc()`, `groupByRefundStatus()`.
- Group/count: `groupByRefundStatus()`, `groupByRefundStatusAs(alias)`, `groupByRefundStatusWithFunction(alias, function)`, `countRefundStatus()` and `countRefundStatusAs(alias)`.
- Forward relation: `refundStatus()` returns const RefundStatus*; constant assignment uses candidate update methods; query `selectRefundStatus()`, `selectRefundStatusWith(RefundStatusRequest<P>)`, `withRefundStatus(RefundStatusRequest<P>)`; expression `getRefundStatus()`.
Field Assist: [return_credit.refund_status](assist/return_credit/fields/refund_status.md).

- Model: `creditNumber()` / `updateCreditNumber(std::string_view)`; changed `changedCreditNumber()`; evaluation `evalCreditNumber()`; expression `getCreditNumber()`.
- Scalar predicates: `withCreditNumberIs`, `withCreditNumberIsNot`, `withCreditNumberGreaterThan`, `withCreditNumberGreaterThanOrEqualTo`, `withCreditNumberLessThan`, `withCreditNumberLessThanOrEqualTo`. Arguments: `std::string_view`.
- Range/set/null predicates: `withCreditNumberBetween(lower, upper)`, `withCreditNumberIn(std::span<const String>)`, `withCreditNumberNotIn(std::span<const String>)`, `withCreditNumberIsNull()`, `withCreditNumberIsNotNull()`.
- Projection/order/group: `selectCreditNumber()`, `orderByCreditNumberAsc()`, `orderByCreditNumberDesc()`, `groupByCreditNumber()`.
- Group/count: `groupByCreditNumber()`, `groupByCreditNumberAs(alias)`, `groupByCreditNumberWithFunction(alias, function)`, `countCreditNumber()` and `countCreditNumberAs(alias)`.
- Scalar aggregate: `sumCreditNumber()` uses alias `"sum_credit_number"`; `sumCreditNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreditNumber()` uses alias `"avg_credit_number"`; `avgCreditNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreditNumber()` uses alias `"min_credit_number"`; `minCreditNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreditNumber()` uses alias `"max_credit_number"`; `maxCreditNumberAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Text predicates: `withCreditNumberContaining(text)`, `withCreditNumberStartingWith(text)`, `withCreditNumberEndingWith(text)`.
Field Assist: [return_credit.credit_number](assist/return_credit/fields/credit_number.md).

- Model: `creditDate()` / `updateCreditDate(const Date&)`; changed `changedCreditDate()`; evaluation `evalCreditDate()`; expression `getCreditDate()`.
- Scalar predicates: `withCreditDateIs`, `withCreditDateIsNot`, `withCreditDateGreaterThan`, `withCreditDateGreaterThanOrEqualTo`, `withCreditDateLessThan`, `withCreditDateLessThanOrEqualTo`. Arguments: `const Date&`.
- Range/set/null predicates: `withCreditDateBetween(lower, upper)`, `withCreditDateIn(std::span<const Date>)`, `withCreditDateNotIn(std::span<const Date>)`, `withCreditDateIsNull()`, `withCreditDateIsNotNull()`.
- Projection/order/group: `selectCreditDate()`, `orderByCreditDateAsc()`, `orderByCreditDateDesc()`, `groupByCreditDate()`.
- Group/count: `groupByCreditDate()`, `groupByCreditDateAs(alias)`, `groupByCreditDateWithFunction(alias, function)`, `countCreditDate()` and `countCreditDateAs(alias)`.
- Scalar aggregate: `sumCreditDate()` uses alias `"sum_credit_date"`; `sumCreditDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreditDate()` uses alias `"avg_credit_date"`; `avgCreditDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreditDate()` uses alias `"min_credit_date"`; `minCreditDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreditDate()` uses alias `"max_credit_date"`; `maxCreditDateAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [return_credit.credit_date](assist/return_credit/fields/credit_date.md).

- Model: `returnedUnits()` / `updateReturnedUnits(const std::int64_t&)`; changed `changedReturnedUnits()`; evaluation `evalReturnedUnits()`; expression `getReturnedUnits()`.
- Scalar predicates: `withReturnedUnitsIs`, `withReturnedUnitsIsNot`, `withReturnedUnitsGreaterThan`, `withReturnedUnitsGreaterThanOrEqualTo`, `withReturnedUnitsLessThan`, `withReturnedUnitsLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withReturnedUnitsBetween(lower, upper)`, `withReturnedUnitsIn(std::span<const std::int64_t>)`, `withReturnedUnitsNotIn(std::span<const std::int64_t>)`, `withReturnedUnitsIsNull()`, `withReturnedUnitsIsNotNull()`.
- Projection/order/group: `selectReturnedUnits()`, `orderByReturnedUnitsAsc()`, `orderByReturnedUnitsDesc()`, `groupByReturnedUnits()`.
- Group/count: `groupByReturnedUnits()`, `groupByReturnedUnitsAs(alias)`, `groupByReturnedUnitsWithFunction(alias, function)`, `countReturnedUnits()` and `countReturnedUnitsAs(alias)`.
- Scalar aggregate: `sumReturnedUnits()` uses alias `"sum_returned_units"`; `sumReturnedUnitsAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgReturnedUnits()` uses alias `"avg_returned_units"`; `avgReturnedUnitsAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minReturnedUnits()` uses alias `"min_returned_units"`; `minReturnedUnitsAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxReturnedUnits()` uses alias `"max_returned_units"`; `maxReturnedUnitsAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationReturnedUnits()` and `standardDeviationReturnedUnitsAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationReturnedUnits()` and `squareRootOfPopulationStandardDeviationReturnedUnitsAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceReturnedUnits()` and `sampleVarianceReturnedUnitsAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceReturnedUnits()` and `samplePopulationVarianceReturnedUnitsAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [return_credit.returned_units](assist/return_credit/fields/returned_units.md).

- Model: `refundMinor()` / `updateRefundMinor(const std::int64_t&)`; changed `changedRefundMinor()`; evaluation `evalRefundMinor()`; expression `getRefundMinor()`.
- Scalar predicates: `withRefundMinorIs`, `withRefundMinorIsNot`, `withRefundMinorGreaterThan`, `withRefundMinorGreaterThanOrEqualTo`, `withRefundMinorLessThan`, `withRefundMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withRefundMinorBetween(lower, upper)`, `withRefundMinorIn(std::span<const std::int64_t>)`, `withRefundMinorNotIn(std::span<const std::int64_t>)`, `withRefundMinorIsNull()`, `withRefundMinorIsNotNull()`.
- Projection/order/group: `selectRefundMinor()`, `orderByRefundMinorAsc()`, `orderByRefundMinorDesc()`, `groupByRefundMinor()`.
- Group/count: `groupByRefundMinor()`, `groupByRefundMinorAs(alias)`, `groupByRefundMinorWithFunction(alias, function)`, `countRefundMinor()` and `countRefundMinorAs(alias)`.
- Scalar aggregate: `sumRefundMinor()` uses alias `"sum_refund_minor"`; `sumRefundMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgRefundMinor()` uses alias `"avg_refund_minor"`; `avgRefundMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minRefundMinor()` uses alias `"min_refund_minor"`; `minRefundMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxRefundMinor()` uses alias `"max_refund_minor"`; `maxRefundMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationRefundMinor()` and `standardDeviationRefundMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationRefundMinor()` and `squareRootOfPopulationStandardDeviationRefundMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceRefundMinor()` and `sampleVarianceRefundMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceRefundMinor()` and `samplePopulationVarianceRefundMinorAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [return_credit.refund_minor](assist/return_credit/fields/refund_minor.md).

- Model: `recoveredCostMinor()` / `updateRecoveredCostMinor(const std::int64_t&)`; changed `changedRecoveredCostMinor()`; evaluation `evalRecoveredCostMinor()`; expression `getRecoveredCostMinor()`.
- Scalar predicates: `withRecoveredCostMinorIs`, `withRecoveredCostMinorIsNot`, `withRecoveredCostMinorGreaterThan`, `withRecoveredCostMinorGreaterThanOrEqualTo`, `withRecoveredCostMinorLessThan`, `withRecoveredCostMinorLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withRecoveredCostMinorBetween(lower, upper)`, `withRecoveredCostMinorIn(std::span<const std::int64_t>)`, `withRecoveredCostMinorNotIn(std::span<const std::int64_t>)`, `withRecoveredCostMinorIsNull()`, `withRecoveredCostMinorIsNotNull()`.
- Projection/order/group: `selectRecoveredCostMinor()`, `orderByRecoveredCostMinorAsc()`, `orderByRecoveredCostMinorDesc()`, `groupByRecoveredCostMinor()`.
- Group/count: `groupByRecoveredCostMinor()`, `groupByRecoveredCostMinorAs(alias)`, `groupByRecoveredCostMinorWithFunction(alias, function)`, `countRecoveredCostMinor()` and `countRecoveredCostMinorAs(alias)`.
- Scalar aggregate: `sumRecoveredCostMinor()` uses alias `"sum_recovered_cost_minor"`; `sumRecoveredCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgRecoveredCostMinor()` uses alias `"avg_recovered_cost_minor"`; `avgRecoveredCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minRecoveredCostMinor()` uses alias `"min_recovered_cost_minor"`; `minRecoveredCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxRecoveredCostMinor()` uses alias `"max_recovered_cost_minor"`; `maxRecoveredCostMinorAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Statistical aggregate: `standardDeviationRecoveredCostMinor()` and `standardDeviationRecoveredCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `squareRootOfPopulationStandardDeviationRecoveredCostMinor()` and `squareRootOfPopulationStandardDeviationRecoveredCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `sampleVarianceRecoveredCostMinor()` and `sampleVarianceRecoveredCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
- Statistical aggregate: `samplePopulationVarianceRecoveredCostMinor()` and `samplePopulationVarianceRecoveredCostMinorAs(alias)`; SQLite requires the corresponding SQL function.
Field Assist: [return_credit.recovered_cost_minor](assist/return_credit/fields/recovered_cost_minor.md).

- Model: `createTime()`; Managed by the generated runtime. Changed `changedCreateTime()`; evaluation `evalCreateTime()`; expression `getCreateTime()`.
- Scalar predicates: `withCreateTimeIs`, `withCreateTimeIsNot`, `withCreateTimeGreaterThan`, `withCreateTimeGreaterThanOrEqualTo`, `withCreateTimeLessThan`, `withCreateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withCreateTimeBetween(lower, upper)`, `withCreateTimeIn(std::span<const Timestamp>)`, `withCreateTimeNotIn(std::span<const Timestamp>)`, `withCreateTimeIsNull()`, `withCreateTimeIsNotNull()`.
- Projection/order/group: `selectCreateTime()`, `orderByCreateTimeAsc()`, `orderByCreateTimeDesc()`, `groupByCreateTime()`.
- Group/count: `groupByCreateTime()`, `groupByCreateTimeAs(alias)`, `groupByCreateTimeWithFunction(alias, function)`, `countCreateTime()` and `countCreateTimeAs(alias)`.
- Scalar aggregate: `sumCreateTime()` uses alias `"sum_create_time"`; `sumCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgCreateTime()` uses alias `"avg_create_time"`; `avgCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minCreateTime()` uses alias `"min_create_time"`; `minCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxCreateTime()` uses alias `"max_create_time"`; `maxCreateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [return_credit.create_time](assist/return_credit/fields/create_time.md).

- Model: `updateTime()`; Managed by the generated runtime. Changed `changedUpdateTime()`; evaluation `evalUpdateTime()`; expression `getUpdateTime()`.
- Scalar predicates: `withUpdateTimeIs`, `withUpdateTimeIsNot`, `withUpdateTimeGreaterThan`, `withUpdateTimeGreaterThanOrEqualTo`, `withUpdateTimeLessThan`, `withUpdateTimeLessThanOrEqualTo`. Arguments: `const Timestamp&`.
- Range/set/null predicates: `withUpdateTimeBetween(lower, upper)`, `withUpdateTimeIn(std::span<const Timestamp>)`, `withUpdateTimeNotIn(std::span<const Timestamp>)`, `withUpdateTimeIsNull()`, `withUpdateTimeIsNotNull()`.
- Projection/order/group: `selectUpdateTime()`, `orderByUpdateTimeAsc()`, `orderByUpdateTimeDesc()`, `groupByUpdateTime()`.
- Group/count: `groupByUpdateTime()`, `groupByUpdateTimeAs(alias)`, `groupByUpdateTimeWithFunction(alias, function)`, `countUpdateTime()` and `countUpdateTimeAs(alias)`.
- Scalar aggregate: `sumUpdateTime()` uses alias `"sum_update_time"`; `sumUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgUpdateTime()` uses alias `"avg_update_time"`; `avgUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minUpdateTime()` uses alias `"min_update_time"`; `minUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxUpdateTime()` uses alias `"max_update_time"`; `maxUpdateTimeAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [return_credit.update_time](assist/return_credit/fields/update_time.md).

- Model: `version()`; Managed by the generated runtime. Changed `changedVersion()`; evaluation `evalVersion()`; expression `getVersion()`.
- Scalar predicates: `withVersionIs`, `withVersionIsNot`, `withVersionGreaterThan`, `withVersionGreaterThanOrEqualTo`, `withVersionLessThan`, `withVersionLessThanOrEqualTo`. Arguments: `const std::int64_t&`.
- Range/set/null predicates: `withVersionBetween(lower, upper)`, `withVersionIn(std::span<const std::int64_t>)`, `withVersionNotIn(std::span<const std::int64_t>)`, `withVersionIsNull()`, `withVersionIsNotNull()`.
- Projection/order/group: `selectVersion()`, `orderByVersionAsc()`, `orderByVersionDesc()`, `groupByVersion()`.
- Group/count: `groupByVersion()`, `groupByVersionAs(alias)`, `groupByVersionWithFunction(alias, function)`, `countVersion()` and `countVersionAs(alias)`.
- Scalar aggregate: `sumVersion()` uses alias `"sum_version"`; `sumVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `avgVersion()` uses alias `"avg_version"`; `avgVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `minVersion()` uses alias `"min_version"`; `minVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
- Scalar aggregate: `maxVersion()` uses alias `"max_version"`; `maxVersionAs(alias)` sets an explicit result alias. Use executeForRows for aggregate outputs.
Field Assist: [return_credit.version](assist/return_credit/fields/version.md).

- Model relation evaluation: `evalSalesLine()` returns a checked entity borrow or Null/NotLoaded.
- Model relation evaluation: `evalRefundStatus()` returns a checked entity borrow or Null/NotLoaded.

## Advanced query execution


Common request methods: `comment(text)`, `purpose(text)`, `filter(expr)`, `andFilter(expr)`, `orFilter(expr)`, `selectSelf()`, `selectSelfFields()`, `limit(n)`, `offset(n)`, `skip(n)`, `hardLimit(n)`, `searchWithText(text)`. Purpose stages an executable type; modifiers remain available.
Embedded child requests must remain unpurposed: select relations, enhance children, facets, relation matching, grouping and aggregates with a child before its purpose() transition. The parent retains its own purpose; ordinary C++ modifiers may appear before or after that parent transition. Keep child comments and filters on the child. Root execution still requires both a nonblank comment and purpose.
Current matching: `matchingIdsOf(child)` tests IDs from the complete child selection, including its paging, ordering and options. The child must be an unpurposed request for the same model or an allowed descendant. `matchingAnyOf(child)` and its alias `matchAnyOf(child)` have different leaf semantics: they split only the child's top-level conjunction, remove direct version criteria, and AND the remaining OR alternatives with the parent's filter. Child projections, ordering and paging do not become leaf criteria. For an inheritance parent, pass a contiguous collection of its generated `<Model>MatchingRequest` values; these combine complete ID subqueries with OR. A single typed child is accepted as a one-element family alternative. Empty family alternatives and version-only leaf criteria add no filter. All inputs must share the checked Context and allocation scope; use `copyTo(user_context)` explicitly before cross-Context composition. A family wrapper does not extend Context lifetime. Unrelated models, purposed children and untyped raw queries are not matching inputs.
Dynamic fields: Q requests provide `selectDynamicFields(selection)`; models provide `dynamicFieldValues()`, `updateDynamicField(code, value)`, `deleteDynamicField(code)` and `hasPendingDynamicMutations()`. Durable fields use the runtime Context provider and audited ledger save; native getters and mutation values remain separate.
Readonly computed properties: `hasDynamicProperty(key)` reports an underscore-key projection even when its value is NULL; `dynamicProperty(key)` returns a borrowed non-NULL value, treating typed NULL and JSON null as absent. False, zero and empty text remain readable. These accessors do not allocate, execute SQL or grant durable dynamic-field write authority; returned values borrow the model's Context.
Context operations: `stream(chunk_size)`, `copyTo(user_context)`, `copyToGlobal(user_context)`, `rebindGlobal(user_context)`. Mutable request copies are independent; retained copies are explicit.
Executable methods (exactly one UserContext argument): `executeForList(user_context)`, `executeForEntityList(user_context)`, `execute(user_context)`, `executeForOne(user_context)`, `executeForStream(user_context)`, `executeForEntity(user_context)`, `executeForRows(user_context)`, `newEntity(user_context)`. Pollable results use `.wait()`; only newEntity returns a managed model directly.
Per-parent Top-N: use the field-specific select...With(child) API and configure the unpurposed child with pageOffset(offset, limit), stable field ordering and optionally topNProbeParentThreshold(threshold). Zero selects the window plan. Omitting the threshold retains the SQLite provider default, including multi-parent probe batching without SQL diagnostics. A nonzero threshold selects bounded probes only while the loaded parent count is at or below it. Each parent retains its own offset/limit; a zero child limit is a loaded empty relation. Relation/aggregate enhancement is unavailable for streams.

Facet membership counts use the full active outer filter, not its visible page. Discover the target's exact reverse-relation count through field Assist and configure it on the facet target before capture. countAs(alias) is an ordinary aggregate, not a replacement for that membership count. Read result.facet(name) and each CompactRow's get(alias); an absent alias is not zero. Selected empty nested facets retain their SmartList metadata. Keep the same business filters for rows, counts and facets.

Expression methods: `tryEval()`, `eval()`, `unwrap()`, `isNull()`, `isNotNull()`, `orIfNull(fallback)`, `orElseIfNull(callback)` and `orDefaultIfNull()`. List expressions add `size()`, `first()` and `get(index)`. `first()` and `get(0)` retain their actual native call metadata; size is an operation. NotLoaded is never a NULL fallback.
Default NULL fallback is available only for scalar payloads with a default value. Strong Business ID payloads have no public default: use a typed `orIfNull(fallback)` or `orElseIfNull(callback)` instead. Missing-load errors never invoke a fallback.
Structured E evaluation: `tryEval()` returns a Context-bound result with `isOk()`, `isErr()`, `value()` and `error()`. Actual NULL is an empty optional success. For NotLoaded, `result.error().to_wire(user_context.memory_resource())` retains the canonical failure and attempted locations, model naming profile, native expression and preload location. No Q method names are guessed. Throwing terminals use `ExpressionLogicError`; `error.diagnostic()` exposes that same structured diagnostic. The expression contains placeholder roots and method metadata, not entity IDs or fallback values. Explicit destination copying is required before closing the source Context.
Expression composition: `map(callback)`, `andThen(node, callback)` and owning scalar `copyTo(user_context)`. Entity/list bindings are checked borrows; temporary entity entries are rejected. Scalar access is an eager snapshot. All Q/E wrappers expire with their scope; Global diagnostics must outlive surviving wrappers.
Save: `AuditedSaveExt<Model>::save(std::move(entity).audit_as("reason"), user_context).wait()`. Allocate requests/models with UserContext and call setup(user_context) once at bootstrap. Use explicit destination copies before closing the owning context. Unknown fields are compile errors.
Sample data: `generateSampleData(user_context, SampleDataPlan{SampleDataScale::Tiny, seed}).wait()` uses Context-bound queries and audited saves. It loads roots/constants, skips missing required dependencies, and generates business rows in depth/name order. Run setup first. Reference selection and numeric values follow the seed/index rules; temporal fields use the wall clock. Repeated calls create additional business rows. Reports and errors belong to UserContext; copy explicitly before close.
Sample failure: generation stops at the first save error; earlier successful saves remain committed. A failed invocation returns an error, and a later invocation may create another business batch.
Sample progress: allocate an application-owned `SampleDataLogSink` through UserContext and register it with `user_context.insert_resource(user_context, static_cast<SampleDataLogSink&>(sink))`. Current generation emits Info records with target `retail_insight_service::sampleData` and real native C++ source coordinates. Override `enabled(user_context, const SampleDataLogMetadata&)` to filter before formatting and `onRecord(user_context, const SampleDataLogRecord&)` to receive level, target, message and `location`. Keep `info(user_context, message)` for legacy emitters; default record delivery forwards to it. Records and metadata are callback borrows: retain them only by an explicit allocator-aware copy into the sink owner's scope. Trusted assembly may install a Global-owned sink; its `memory_resource()` identifies that owner. Missing/disabled sinks do not format records. Pending re-polls do not repeat start; cancellation/failure emits no successful completion. Callbacks cannot close their active Context or owner. This sink does not replace SQL diagnostics or audit sinks.
Deletion: `entity.markForDeletion()` records deletion in the ledger and returns the model for chaining. Save through the audited save API; marking alone does not execute SQL. Versioned SQLite models use the runtime soft-delete protocol.
Recovery: load a complete tombstone with `deletedRowsOnly()`, call `entity.markToRecover()` and use the same audited Save. Marking only records lifecycle intent; no dummy field edit or separate recovery executor is needed. The shared runtime checks the loaded negative original version and complete scalar state, persists optional business edits with recovery and advances the root version once. A stale tombstone, incomplete target or live row must not be silently recovered. The model's Soft delete action contains the complete recovery example.
Projection shortcuts: `selectSelfFields()` and `selectSelfWithoutParent()` both select native fields, including inherited fields as the original generator does. `selectAll()` also selects forward and reverse to-one relations; `selectChildren()` adds reverse collections, and `selectAny()` aliases it. These do not replace `enhanceChildrenIfNeeded()` for polymorphic descendants. Named relation selections can include soft-deleted child rows; they do not automatically apply a child Q entry's default live-row filter. Use an explicit select...With(child_request) to carry the child's filters and projection.
Runtime attachment: `entity.attachRuntimeStateRecursive(target_state)` adopts pending mutations and preserves the entity's loaded snapshot. It recursively attaches stored forward objects; it does not load relations or traverse graph lookups/reverse collections. Both states must belong to the same Context; cross-domain retention requires an explicit destination copy.
## Business IDs
## Model relation evaluation
Model evalX() and E.getX() share the runtime relation rules. Loaded empty lists are values, selected empty to-one relations are Null, and missing views are NotLoaded. Returned entity/list values are checked Context borrows. Reverse XHandle() methods expose the immutable query-installed view; existing mutable list getters remain explicit model-local graph construction adapters. No getter performs implicit SQL.
## Checker and behavior assembly
Current Checkers separate automatic Fix from read-only Check. Override `fixModel(...)` for an eligible automatic change and `checkModel(user_context, constEntity, status, location, results)` for validation. The concrete names use the generated model type. The default Fix delegates to the retained `checkAndFixModel(...)` custom hook. Read-only Check runs even when automatic Fix is skipped. Declare application-owned automatic fields through `customContextFields()`; the runtime mutation adapter combines these with generated managed fields when determining independent business changes. Model bounds inspect canonical finalized values after Fix, preserving absent and NULL values rather than validating materialized defaults.
Configured create/update functions delegate to `user_context.context_fix_value<T>(...)`. Install a trusted `ContextFixResolver` with `user_context.set_context_fix_resolver(...)` before execution. Function arguments and Context/Clock provenance come from the model; resolver failures become field findings. This synchronous hook cannot await external work.
Model JSON: all four module assembly variants install the Context-owned strict codec from `generatedEntityJsonModel(user_context)`. Use `user_context.encode_entity_json(entity, generatedJsonFieldNamingProfile())` and `user_context.decode_entity_json<Model>(payload, generatedJsonFieldNamingProfile())`. These runtime methods return a Result with either the typed value or a structured entity_json::Error. Omitted fields stay NotLoaded, NULL remains explicit, and loaded empty collections remain empty. Decoded client data does not authorize Save or replace authoritative loading. No codec operation performs implicit SQL.
Batch model JSON: `generatedEntityJsonModel(user_context).deserialize_many<Model>(user_context, payload, generatedJsonFieldNamingProfile())` delegates an entity array to the shared runtime codec and returns a Result containing a Context-owned vector of typed models. Array order is retained; omitted fields, NULL and nested relations keep the same rules as single-entity decoding. A failure returns the structured error for the array operation, including its indexed location where supplied by the runtime. Decoding is not a persistence operation. Copy any retained data into its destination Context explicitly.
Wire metadata: `generatedWireFieldMappings(user_context)` returns Context-owned maps of complete predefined fields, including inherited fields, from canonical identity to the model's JSON spelling. It does not rename relations to FK storage keys. `generatedWireFieldAliases(user_context)` is the separately defined empty legacy-alias map. Copy explicitly to retain data beyond Context close.
`configureRuntime(user_context, filename)` installs generated metadata, checkers and behaviors, the SQLite provider, scoped persistent IDs and the application executor. It does not create schema. `setup(user_context, filename)` performs that configuration and waits for `user_context.ensure_schema().wait()`; its default filename is `:memory:`.
Use `module(user_context)` for metadata-only registration, or `moduleWithCheckers(user_context)`, `moduleWithBehaviors(user_context)` or `moduleWithBehaviorsAndCheckers(user_context)` for explicit assembly. Keep handwritten logic outside generated files.
For custom assembly, call `configureRuntime(user_context, filename)` first, then register application-owned Checker/Behavior overrides with a module and apply it before `user_context.ensure_schema().wait()` or business execution. Calling `configureRuntime` or `setup` again installs defaults and replaces those registrations.
Default Checker and Behavior registrations are portable factory descriptions. Module application constructs their resources in the receiving UserContext, including `into_context` assembly. Applying the same module to independent Contexts creates independent defaults. Explicit custom registrations retain their declared owner and borrow lifetime; they are not implicitly copied or promoted to Global. The last registration for an entity replaces its preceding default or explicit registration.
Outer transactions: include `<teaql/runtime/transaction.hpp>` and use `user_context.execute_in_transaction<ServiceRuntimeExecutor, ResultType>(callback)` or `execute_in_send_transaction` at the corresponding runtime boundary. The callback returns a Context-owned AsyncOperation and receives a `TransactionScope<ServiceRuntimeExecutor>`. Use `scope.save_audited(...)` for an audited generated model and `scope.query(...)`, `scope.mutate(...)` or `scope.entity_data_service(...)` for transaction-owned execution. Ordinary Q execution through the surrounding UserContext does not join this transaction. Pending mutation intent remains until the enclosing commit; rollback retains it for retry. Audits are delivered after commit and discarded on rollback. An AuditAfterCommit error means persistence committed and must not be retried as a rolled-back operation. C++ Context ownership remains on its owner thread; the Send spelling does not transfer threads.
All four module factories register schema bootstrap. Schema initialization prepares the generated Domain Root and active-root binding; reuse that root instead of inserting a second ID 1. Repeated initialization preserves existing root values. Bootstrap errors propagate; do not treat a failed `setup` as a usable initialized Context.
- Extend `RetailGroupCheckerLogic` and override `checkAndFixRetailGroup(user_context, entity, status, location, results)`. Allocate logic in an explicit Context, create `RetailGroupChecker` with that logic and register its `TypedEntityChecker` adapter. Override `fixRetailGroup(...)` and `checkRetailGroup(...)` for separate hooks. Built-in eligible Context fixes precede custom Fix; eligible update-load checks precede the read-only custom Check.
- `RetailGroupBehavior` preserves the EntityDataServiceBehavior SPI; runtime hook names retain snake_case.
- Extend `SalesRegionCheckerLogic` and override `checkAndFixSalesRegion(user_context, entity, status, location, results)`. Allocate logic in an explicit Context, create `SalesRegionChecker` with that logic and register its `TypedEntityChecker` adapter. Override `fixSalesRegion(...)` and `checkSalesRegion(...)` for separate hooks. Built-in eligible Context fixes precede custom Fix; eligible update-load checks precede the read-only custom Check.
- `SalesRegionBehavior` preserves the EntityDataServiceBehavior SPI; runtime hook names retain snake_case.
- Extend `RetailStoreCheckerLogic` and override `checkAndFixRetailStore(user_context, entity, status, location, results)`. Allocate logic in an explicit Context, create `RetailStoreChecker` with that logic and register its `TypedEntityChecker` adapter. Override `fixRetailStore(...)` and `checkRetailStore(...)` for separate hooks. Built-in eligible Context fixes precede custom Fix; eligible update-load checks precede the read-only custom Check.
- `RetailStoreBehavior` preserves the EntityDataServiceBehavior SPI; runtime hook names retain snake_case.
- Extend `MemberAccountCheckerLogic` and override `checkAndFixMemberAccount(user_context, entity, status, location, results)`. Allocate logic in an explicit Context, create `MemberAccountChecker` with that logic and register its `TypedEntityChecker` adapter. Override `fixMemberAccount(...)` and `checkMemberAccount(...)` for separate hooks. Built-in eligible Context fixes precede custom Fix; eligible update-load checks precede the read-only custom Check.
- `MemberAccountBehavior` preserves the EntityDataServiceBehavior SPI; runtime hook names retain snake_case.
- Extend `ProductCategoryCheckerLogic` and override `checkAndFixProductCategory(user_context, entity, status, location, results)`. Allocate logic in an explicit Context, create `ProductCategoryChecker` with that logic and register its `TypedEntityChecker` adapter. Override `fixProductCategory(...)` and `checkProductCategory(...)` for separate hooks. Built-in eligible Context fixes precede custom Fix; eligible update-load checks precede the read-only custom Check.
- `ProductCategoryBehavior` preserves the EntityDataServiceBehavior SPI; runtime hook names retain snake_case.
- Extend `StockItemCheckerLogic` and override `checkAndFixStockItem(user_context, entity, status, location, results)`. Allocate logic in an explicit Context, create `StockItemChecker` with that logic and register its `TypedEntityChecker` adapter. Override `fixStockItem(...)` and `checkStockItem(...)` for separate hooks. Built-in eligible Context fixes precede custom Fix; eligible update-load checks precede the read-only custom Check.
- `StockItemBehavior` preserves the EntityDataServiceBehavior SPI; runtime hook names retain snake_case.
- Extend `SalesChannelCheckerLogic` and override `checkAndFixSalesChannel(user_context, entity, status, location, results)`. Allocate logic in an explicit Context, create `SalesChannelChecker` with that logic and register its `TypedEntityChecker` adapter. Override `fixSalesChannel(...)` and `checkSalesChannel(...)` for separate hooks. Built-in eligible Context fixes precede custom Fix; eligible update-load checks precede the read-only custom Check.
- `SalesChannelBehavior` preserves the EntityDataServiceBehavior SPI; runtime hook names retain snake_case.
- Extend `OrderStatusCheckerLogic` and override `checkAndFixOrderStatus(user_context, entity, status, location, results)`. Allocate logic in an explicit Context, create `OrderStatusChecker` with that logic and register its `TypedEntityChecker` adapter. Override `fixOrderStatus(...)` and `checkOrderStatus(...)` for separate hooks. Built-in eligible Context fixes precede custom Fix; eligible update-load checks precede the read-only custom Check.
- `OrderStatusBehavior` preserves the EntityDataServiceBehavior SPI; runtime hook names retain snake_case.
- Extend `SalesOrderCheckerLogic` and override `checkAndFixSalesOrder(user_context, entity, status, location, results)`. Allocate logic in an explicit Context, create `SalesOrderChecker` with that logic and register its `TypedEntityChecker` adapter. Override `fixSalesOrder(...)` and `checkSalesOrder(...)` for separate hooks. Built-in eligible Context fixes precede custom Fix; eligible update-load checks precede the read-only custom Check.
- `SalesOrderBehavior` preserves the EntityDataServiceBehavior SPI; runtime hook names retain snake_case.
- Extend `SalesLineCheckerLogic` and override `checkAndFixSalesLine(user_context, entity, status, location, results)`. Allocate logic in an explicit Context, create `SalesLineChecker` with that logic and register its `TypedEntityChecker` adapter. Override `fixSalesLine(...)` and `checkSalesLine(...)` for separate hooks. Built-in eligible Context fixes precede custom Fix; eligible update-load checks precede the read-only custom Check.
- `SalesLineBehavior` preserves the EntityDataServiceBehavior SPI; runtime hook names retain snake_case.
- Extend `RefundStatusCheckerLogic` and override `checkAndFixRefundStatus(user_context, entity, status, location, results)`. Allocate logic in an explicit Context, create `RefundStatusChecker` with that logic and register its `TypedEntityChecker` adapter. Override `fixRefundStatus(...)` and `checkRefundStatus(...)` for separate hooks. Built-in eligible Context fixes precede custom Fix; eligible update-load checks precede the read-only custom Check.
- `RefundStatusBehavior` preserves the EntityDataServiceBehavior SPI; runtime hook names retain snake_case.
- Extend `ReturnCreditCheckerLogic` and override `checkAndFixReturnCredit(user_context, entity, status, location, results)`. Allocate logic in an explicit Context, create `ReturnCreditChecker` with that logic and register its `TypedEntityChecker` adapter. Override `fixReturnCredit(...)` and `checkReturnCredit(...)` for separate hooks. Built-in eligible Context fixes precede custom Fix; eligible update-load checks precede the read-only custom Check.
- `ReturnCreditBehavior` preserves the EntityDataServiceBehavior SPI; runtime hook names retain snake_case.
Aggregate composition: `parent.includePendingMutationsFrom(child)` copies the child's pending additions, updates and deletions into the parent's Context for its next audited Save. Set modeled relationships before composition. It returns a checked Result; it does not load a relation, run SQL or save either object. The source retains its pending ledger for retry; original-version conflicts reject composition without partially merging. Cross-domain composition is an explicit destination copy: nested values and snapshots belong to the receiving Context, and closing the source does not invalidate them. It does not rebind the source object or extend either Context lifetime. The runtime owns ledger merging and Context validation.
