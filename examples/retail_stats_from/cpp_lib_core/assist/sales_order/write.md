# Write Assist for `sales_order`

Apply domain changes to the modeled fields, give each save a business reason and persist the audited root through the same UserContext.

## Update

Canonical model: `sales_order`; C++ type: `SalesOrder`.

Use this action only after trusted Context/runtime and schema initialization. Choose writable fields from the [model/field index](../../ASSIST.md). The example changes the modeled `order_number` field. Do not mass-assign request JSON or accept runtime capabilities from input. Modeled roots/constants use governed startup reconciliation; these examples do not replace bootstrap.

The following is complete C++ source. It uses the generated require_value helper to report Result errors as exceptions; inspect the original Result first when typed error handling is needed.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace retail_insight_service::assist_workflows::sales_order {
inline std::optional<std::reference_wrapper<const SalesOrder>> changeOrderNumber(
    ::teaql::UserContext& user_context, std::uint64_t id, std::string_view new_value) {
    auto Q = user_context.queries<query_factory>();
    auto request = Q.salesOrders()
        .selectSelfFields()
        .withIdIs(id)
        .comment("what: load the sales_order with its current version")
        .purpose("why: apply a requested change to its order_number");
    const auto& existing = require_value(request.executeForOne(user_context).wait());
    if (!existing) {
        return std::nullopt;
    }

    auto& entity = user_context.make<SalesOrder>(*existing);
    entity.updateOrderNumber(new_value);
    const auto& saved = require_value(AuditedSaveExt<SalesOrder>::save(
        std::move(entity).audit_as("Apply the requested sales_order order_number change"),
        user_context).wait());
    return std::cref(saved);
}

template<::teaql::LedgerEntity Child>
inline void includeChildForUpdate(::retail_insight_service::SalesOrder& parent, const Child& child) {
    ::retail_insight_service::require_value(parent.includePendingMutationsFrom(child));
}
}
```

Returned entities, lists, references and scalar wrappers borrow their allocation Context; they do not extend its lifetime. Consume/destroy them before close or make an explicit destination copy. For update/delete, the explicit managed editable copy preserves loaded state and original version; it is not JSON hydration or graph composition. Never use a minimal or reduced scalar projection for a save target.

Do not retry an after-commit audit-delivery error as a rolled-back transaction.

### Explicit graph composition

Prepare the child with its own Write guide and set its modeled parent-reference ID using field Assist before calling the composition helper above. Load an existing parent with complete scalar state. The helper checks the Result from includePendingMutationsFrom; it copies pending intent into the parent and performs no query, Fix, Save or SQL. Save only the audited root. It retains the source child's ledger; if the child changes again, include its final intent again before saving or retrying the root.

For an additional child-local reason, consume its validated audit wrapper with `std::move(child).audit_as(reason).into_entity()` before composition. This existing runtime operation applies the reason without a separate Save or fabricated trace nodes. A child without a local reason inherits the root reason. Never join unrelated operations implicitly through Context or infer ancestry from the order of include calls.

Pending-only composition does not initialize a joined child's required Context fields or automatically run every joined child Checker. Follow the trusted participant preparation and validation boundary in the [model index](../../ASSIST.md). Cross-domain composition explicitly copies into the parent's Context; it does not rebind the source or extend either Context lifetime.

## Save multiple changes in one transaction

Prepare two distinct, editable business roots in this UserContext. For example, prepare two sales_order changes that must be saved together. Pass them to `saveTogether`, which consumes their audited values. Each save uses `scope.save_audited(...)`. If the first save fails, the second is skipped. If the second fails, its error reaches the transaction boundary and the first save rolls back.

```cpp
#include <retail_insight_service.hpp>
#include <teaql/runtime/transaction.hpp>
#include <utility>

namespace retail_insight_service::assist_workflows::sales_order {
inline const ::teaql::Result<SalesOrder, ::teaql::RuntimeError>& saveTogether(
    ::teaql::UserContext& user_context, SalesOrder& first, SalesOrder& second) {
    using SaveResult = ::teaql::Result<SalesOrder, ::teaql::RuntimeError>;
    using Scope = ::teaql::TransactionScope<ServiceRuntimeExecutor>;
    return user_context.execute_in_transaction<ServiceRuntimeExecutor, SalesOrder>(
        [&](const Scope& scope) -> ::teaql::AsyncOperation<SaveResult>& {
            auto& first_save = scope.save_audited(
                std::move(first).audit_as("Apply the first sales_order change"));
            if (!first_save.wait()) {
                return first_save;
            }
            return scope.save_audited(
                std::move(second).audit_as("Apply the second sales_order change"));
        }).wait();
}
}
```

Read the returned Result before reporting success. An `AuditAfterCommit` error means the writes committed and audit delivery failed. See the [model index](../../ASSIST.md) for operations that must join the same transaction.

## Create

Canonical model: `sales_order`; C++ type: `SalesOrder`.

Use this action only after trusted Context/runtime and schema initialization. Choose writable fields from the [model/field index](../../ASSIST.md). The initialize/change callback accepts the typed model; implement the operation's explicit writable-field allow-list there. Do not mass-assign request JSON or accept runtime capabilities from input. Modeled roots/constants use governed startup reconciliation; these examples do not replace bootstrap.

The following is complete C++ source. It uses the generated require_value helper to report Result errors as exceptions; inspect the original Result first when typed error handling is needed.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <utility>

namespace retail_insight_service::assist_workflows::sales_order {
template<class Initialize>
inline const ::retail_insight_service::SalesOrder& create(::teaql::UserContext& user_context, Initialize&& initialize) {
    auto Q = user_context.queries<::retail_insight_service::query_factory>();
    auto& entity = Q.salesOrders()
        .comment("what: initialize a business entity")
        .purpose("why: prepare an authorized creation")
        .newEntity(user_context);
    std::invoke(initialize, entity);
    return ::retail_insight_service::require_value(::retail_insight_service::AuditedSaveExt<::retail_insight_service::SalesOrder>::save(
        std::move(entity).audit_as("business reason: create the authorized entity"), user_context).wait());
}

template<::teaql::LedgerEntity Child>
inline void includeChildForCreation(::retail_insight_service::SalesOrder& parent, const Child& child) {
    ::retail_insight_service::require_value(parent.includePendingMutationsFrom(child));
}
}
```

Returned entities, lists, references and scalar wrappers borrow their allocation Context; they do not extend its lifetime. Consume/destroy them before close or make an explicit destination copy. For update/delete, the explicit managed editable copy preserves loaded state and original version; it is not JSON hydration or graph composition. Never use a minimal or reduced scalar projection for a save target.

Do not retry an after-commit audit-delivery error as a rolled-back transaction.

### Explicit graph composition

Prepare the child with its own Write guide and set its modeled parent-reference ID using field Assist before calling the composition helper above. Load an existing parent with complete scalar state. The helper checks the Result from includePendingMutationsFrom; it copies pending intent into the parent and performs no query, Fix, Save or SQL. Save only the audited root. It retains the source child's ledger; if the child changes again, include its final intent again before saving or retrying the root.

For an additional child-local reason, consume its validated audit wrapper with `std::move(child).audit_as(reason).into_entity()` before composition. This existing runtime operation applies the reason without a separate Save or fabricated trace nodes. A child without a local reason inherits the root reason. Never join unrelated operations implicitly through Context or infer ancestry from the order of include calls.

Pending-only composition does not initialize a joined child's required Context fields or automatically run every joined child Checker. Follow the trusted participant preparation and validation boundary in the [model index](../../ASSIST.md). Cross-domain composition explicitly copies into the parent's Context; it does not rebind the source or extend either Context lifetime.

## Soft delete and recovery

Canonical model: `sales_order`; C++ type: `SalesOrder`.

Use this action only after trusted Context/runtime and schema initialization. Choose writable fields from the [model/field index](../../ASSIST.md). The initialize/change callback accepts the typed model; implement the operation's explicit writable-field allow-list there. Do not mass-assign request JSON or accept runtime capabilities from input. Modeled roots/constants use governed startup reconciliation; these examples do not replace bootstrap.

The following is complete C++ source. It uses the generated require_value helper to report Result errors as exceptions; inspect the original Result first when typed error handling is needed.

```cpp
#include <retail_insight_service.hpp>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <utility>

namespace retail_insight_service::assist_workflows::sales_order {
inline bool erase(::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<::retail_insight_service::query_factory>();
    const auto& existing = ::retail_insight_service::require_value(Q.salesOrders().selectSelfFields().withIdIs(id)
        .comment("what: load the current entity for soft deletion")
        .purpose("why: retain its original optimistic version")
        .executeForOne(user_context).wait());
    if (!existing) {
        return false;
    }
    auto& entity = user_context.make<::retail_insight_service::SalesOrder>(*existing);
    entity.markForDeletion();
    ::retail_insight_service::require_value(::retail_insight_service::AuditedSaveExt<::retail_insight_service::SalesOrder>::save(
        std::move(entity).audit_as("business reason: soft delete the authorized entity"), user_context).wait());
    return true;
}

inline bool recover(::teaql::UserContext& user_context, std::uint64_t id) {
    auto Q = user_context.queries<::retail_insight_service::query_factory>();
    const auto& existing = ::retail_insight_service::require_value(Q.salesOrders().selectSelfFields().withIdIs(id)
        .deletedRowsOnly().limit(1)
        .comment("what: load the complete tombstone for recovery")
        .purpose("why: retain its original negative version for an authorized recovery")
        .executeForOne(user_context).wait());
    if (!existing) {
        return false;
    }
    auto& entity = user_context.make<::retail_insight_service::SalesOrder>(*existing);
    entity.markToRecover();
    ::retail_insight_service::require_value(::retail_insight_service::AuditedSaveExt<::retail_insight_service::SalesOrder>::save(
        std::move(entity).audit_as("business reason: recover the authorized entity"), user_context).wait());
    return true;
}
}
```

Returned entities, lists, references and scalar wrappers borrow their allocation Context; they do not extend its lifetime. Consume/destroy them before close or make an explicit destination copy. For update/delete, the explicit managed editable copy preserves loaded state and original version; it is not JSON hydration or graph composition. Never use a minimal or reduced scalar projection for a save target.

Do not retry an after-commit audit-delivery error as a rolled-back transaction.

### Recovery and lifecycle checks

The complete recover function queries only tombstones and returns false for a missing or live row. markToRecover records intent; the ordinary audited Save owns admission, Policy, persistence and audit. Optional modeled field changes can accompany recovery; a dummy edit is not required. Preserve the negative original version and load all scalar fields. Stale or incomplete targets fail rather than silently becoming updates. Joined recovery uses the same root version and transaction as inherited field changes. Check normal and deleted-only visibility, stale copies, rollback and audit lineage. A separate related participant must be included explicitly in its intended root graph; see [Update](#update) in this guide.

## Write fields for this model

Use these generated methods to assign the fields the operation allows. Request `cpp-assist-query/sales_order.<field>` for field-level help.

| Model field | Write API or owner |
| --- | --- |
| [`id`](fields/id.md) | Managed by the generated runtime. |
| [`retail_store`](fields/retail_store.md) | `updateRetailStoreId(const std::uint64_t&)`, `updateRetailStore(const RetailStore&)` |
| [`member_account`](fields/member_account.md) | `updateMemberAccountId(const std::uint64_t&)`, `updateMemberAccount(const MemberAccount&)` |
| [`sales_channel`](fields/sales_channel.md) | Use the modeled candidate methods. `updateSalesChannelToOnline()`, `updateSalesChannelToCounter()` |
| [`order_status`](fields/order_status.md) | Use the modeled candidate methods. `updateOrderStatusToDraft()`, `updateOrderStatusToConfirmed()`, `updateOrderStatusToPaid()`, `updateOrderStatusToCancelled()` |
| [`order_number`](fields/order_number.md) | `updateOrderNumber(std::string_view)` |
| [`business_date`](fields/business_date.md) | `updateBusinessDate(const Date&)` |
| [`currency_code`](fields/currency_code.md) | `updateCurrencyCode(std::string_view)` |
| [`total_minor`](fields/total_minor.md) | `updateTotalMinor(const std::int64_t&)` |
| [`cost_minor`](fields/cost_minor.md) | `updateCostMinor(const std::int64_t&)` |
| [`create_time`](fields/create_time.md) | Managed by the generated runtime. |
| [`update_time`](fields/update_time.md) | Managed by the generated runtime. |
| [`version`](fields/version.md) | Managed by the generated runtime. |
