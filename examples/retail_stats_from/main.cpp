#include <retail_insight_service.hpp>

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>

using namespace retail_insight_service;

namespace {
const SmartList<RetailStore>& dashboard(UserContext& user_context) {
    auto Q = user_context.queries<query_factory>();
    auto orders = [&] {
        return Q.salesOrdersMinimal()
            .withBusinessDateGreaterThanOrEqualTo(Date::parse("2026-10-01").value())
            .withBusinessDateLessThan(Date::parse("2026-11-01").value())
            .withCurrencyCodeIs("CNY")
            .countAs("orders")
            .sumTotalMinorAs("amount")
            .limit(100);
    };
    auto paid = [&] {
        return orders().withOrderStatusIsPaid();
    };
    auto status = orders().groupByOrderStatusAs("status").comment("Include drafts");
    auto channel = paid().groupBySalesChannelAs("channel").comment("Compare channels");
    auto member = paid().groupByMemberAccountAs("member").comment("Identify buyers");
    auto day = paid().groupByBusinessDateAs("day").comment("Track daily sales");
    auto request = Q.retailStoresMinimal()
                       .selectStoreCode()
                       .statsFromSalesOrdersAs("byStatus", status)
                       .statsFromSalesOrdersAs("byChannel", channel)
                       .statsFromSalesOrdersAs("byMember", member)
                       .statsFromSalesOrdersAs("byDay", day)
                       .orderByStoreCodeAsc()
                       .limit(10)
                       .comment("Read October store sales with four independent breakdowns")
                       .purpose("Compare all orders and paid sales across stores");
    return require_value(request.executeForList(user_context).wait());
}

template <class T>
std::uint64_t save(UserContext& user_context, T& entity, std::string_view reason) {
    return require_value(
               AuditedSaveExt<T>::save(std::move(entity).audit_as(reason), user_context).wait())
        .id();
}

struct Members {
    std::uint64_t a;
    std::uint64_t b;
};

Members seed(UserContext& user_context) {
    auto Q = user_context.queries<query_factory>();
    auto roots = Q.retailGroupsMinimal()
                     .limit(2)
                     .comment("Read the chain created by schema initialization")
                     .purpose("Link stores and members to the same chain");
    const auto& chains = require_value(roots.executeForList(user_context).wait());
    if (chains.len() != 1) {
        throw std::runtime_error("Expected one retail chain");
    }
    auto root = chains[0].id();
    auto& region = Q.salesRegions()
                       .comment("Create the East region")
                       .purpose("Organize the test stores")
                       .newEntity(user_context);
    region.updateRetailGroupId(root).updateRegionCode("EAST").updateName("East");
    auto region_id = save(user_context, region, "Register the sales region");
    auto store = [&](std::string_view code) {
        auto& shop = Q.retailStores()
                         .comment("Create a store")
                         .purpose("Compare stores including those without sales")
                         .newEntity(user_context);
        shop.updateSalesRegionId(region_id).updateStoreCode(code).updateName(code).updateFloorSqm(
            800);
        return save(user_context, shop, "Register a retail store");
    };
    auto member = [&](std::string_view code) {
        auto& buyer = Q.memberAccounts()
                          .comment("Create a member")
                          .purpose("Identify repeat buyers across stores")
                          .newEntity(user_context);
        buyer.updateRetailGroupId(root).updateMemberCode(code);
        return save(user_context, buyer, "Register a member");
    };
    auto order = [&](std::string_view no,
                     std::uint64_t shop,
                     std::uint64_t buyer,
                     std::string_view date,
                     bool online,
                     bool paid,
                     std::int64_t amount,
                     std::string_view currency = "CNY") {
        auto& sale = Q.salesOrders()
                         .comment("Create an order")
                         .purpose("Check the monthly store report")
                         .newEntity(user_context);
        sale.updateRetailStoreId(shop)
            .updateMemberAccountId(buyer)
            .updateOrderNumber(no)
            .updateBusinessDate(Date::parse(date).value())
            .updateCurrencyCode(currency)
            .updateTotalMinor(amount)
            .updateCostMinor(0);
        if (online) {
            sale.updateSalesChannelToOnline();
        } else {
            sale.updateSalesChannelToCounter();
        }
        if (paid) {
            sale.updateOrderStatusToPaid();
        } else {
            sale.updateOrderStatusToDraft();
        }
        save(user_context, sale, "Record a sample order");
    };
    const auto e1 = store("E1"), e2 = store("E2"), e3 = store("E3");
    const auto a = member("A"), b = member("B");
    order("SO-1", e1, a, "2026-10-02", true, true, 20000);
    order("SO-2", e1, a, "2026-10-02", true, false, 10000);
    order("SO-3", e2, b, "2026-10-03", true, true, 30000);
    order("SO-4", e2, a, "2026-10-04", false, true, 90000);
    order("SO-5", e3, b, "2026-11-01", false, true, 777);
    order("SO-6", e3, b, "2026-10-02", true, true, 888, "USD");
    return {a, b};
}

struct Group {
    std::uint64_t key;
    std::uint64_t orders;
    std::int64_t amount;
    std::string_view day{};
};

void check(const RetailStore& store,
           std::string_view alias,
           std::string_view key,
           std::initializer_list<Group> expected) {
    auto found = store.dynamic.find(alias);
    if (found == store.dynamic.end()) {
        throw std::runtime_error("Missing statistics alias");
    }
    const auto* rows = found->second.as_list();
    if (!rows || rows->size() != expected.size()) {
        throw std::runtime_error("Unexpected group count");
    }
    for (const auto& group : expected) {
        bool matched = std::any_of(rows->begin(), rows->end(), [&](const Value& entry) {
            const auto* row = entry.as_object();
            if (!row || !row->contains(key) || !row->contains("orders") ||
                !row->contains("amount")) {
                throw std::runtime_error("Missing dimension or measure");
            }
            const auto& dimension = row->find(key)->second;
            const bool match = group.day.empty() ? dimension.try_u64() == group.key
                                                 : dimension.try_date() == Date::parse(group.day);
            return match && row->find("orders")->second.try_u64() == group.orders &&
                   row->find("amount")->second.try_i64() == group.amount;
        });
        if (!matched) {
            throw std::runtime_error("Unexpected group values");
        }
    }
    std::cout << store.storeCode() << ' ' << alias << " groups " << rows->size() << '\n';
}
}

int main() {
    GlobalContext global;
    auto owner = global.make_user_context();
    auto& user_context = *owner;
    try {
        setup(user_context);
        const auto [a, b] = seed(user_context);
        const auto& stores = dashboard(user_context);
        if (stores.len() != 3 || stores[0].storeCode() != "E1" || stores[1].storeCode() != "E2" ||
            stores[2].storeCode() != "E3") {
            throw std::runtime_error("Expected stores E1, E2 and E3");
        }
        constexpr std::uint64_t draft = 1001, paid = 1003, online = 1001, counter = 1002;
        check(stores[0], "byStatus", "status", {{draft, 1, 10000}, {paid, 1, 20000}});
        check(stores[0], "byChannel", "channel", {{online, 1, 20000}});
        check(stores[0], "byMember", "member", {{a, 1, 20000}});
        check(stores[0], "byDay", "day", {{0, 1, 20000, "2026-10-02"}});
        check(stores[1], "byStatus", "status", {{paid, 2, 120000}});
        check(stores[1], "byChannel", "channel", {{online, 1, 30000}, {counter, 1, 90000}});
        check(stores[1], "byMember", "member", {{b, 1, 30000}, {a, 1, 90000}});
        check(
            stores[1], "byDay", "day", {{0, 1, 30000, "2026-10-03"}, {0, 1, 90000, "2026-10-04"}});
        check(stores[2], "byStatus", "status", {});
        check(stores[2], "byChannel", "channel", {});
        check(stores[2], "byMember", "member", {});
        check(stores[2], "byDay", "day", {});
        std::cout << "PASS C++ statsFrom: 3 stores, 4 breakdowns, 12 groups\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
