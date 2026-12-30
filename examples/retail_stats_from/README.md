# Case 008 · Store sales in four dimensions with C++

A store manager needs to compare the order queue with paid revenue. One
typed store query returns four independent breakdowns for October 2026.
The database computes each count and sum. The application never fetches
order lists to calculate totals.

Use the [native toolchain](../../docs/development_toolchain.md) and the
repository's usual reference setup for CTest. From the runtime root run

```sh
source scripts/toolchains/activate.sh
cmake --preset native
cmake --build --preset native --target teaql_retail_stats_from
TEAQL_LOG_ENDPOINT=off ./build_native_current/teaql_retail_stats_from
ctest --test-dir build_native_current -R '^example_retail_stats_from$' --output-on-failure
```

The target builds [main.cpp](main.cpp) with the checked-in
[domain library](cpp_lib_core/lib) and the local SQLite provider. It creates
an in-memory database and saves six orders with audit reasons. It checks
the exact dimensions and measures of all 12 groups.

## How to read the report

| Alias | Orders included | Group key |
| --- | --- | --- |
| `byStatus` | All | Order status |
| `byChannel` | Paid | Sales channel |
| `byMember` | Paid | Member account |
| `byDay` | Paid | Business date |

E1 has a 10,000-fen draft and a 20,000-fen paid order. Only the status
breakdown includes the draft. E2 has two paid orders worth 120,000 fen,
split across two channels. E3 still appears with no matching groups.
The query excludes both a November 1 order and an October USD order.

In `dashboard`, `orders()` and `paid()` create new child requests with
separate filters and comments. The four `statsFromSalesOrdersAs` calls
capture those requests. The keys for status, channel and member are IDs.
Read each alias through `store.dynamic.find(alias)` and inspect the returned
list of objects before the owning UserContext closes. An empty group list
is distinct from a missing projection.

One parent execution can issue multiple SQL statements. A separate child
request per alias keeps the four dimensions independent. A single grouping
on all four fields would instead produce their intersections.

## Find the generated methods with Assist

Start at the [model index](cpp_lib_core/ASSIST.md), then open
[the store's order collection](cpp_lib_core/assist/retail_store/fields/sales_order_list.md),
[status](cpp_lib_core/assist/sales_order/fields/order_status.md)
and [order amount](cpp_lib_core/assist/sales_order/fields/total_minor.md).
These files come from the same generator as the library.
