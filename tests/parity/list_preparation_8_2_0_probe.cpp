#include <cpp_native_metadata.hpp>
#include <teaql/core/debug.hpp>
#include <teaql/core/query_debug.hpp>
#include <charconv>
#include <iostream>

int main() {
    using namespace teaql;
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    {
        auto memory = user_context->memory_resource();
        Json::Array values(memory);
        for (std::uint64_t ceiling : {10000, 20000}) {
            for (std::string_view outer : {"unlimited", "zero", "excess"}) {
                for (std::string_view nested : {"unlimited", "zero", "ordinary", "excess"}) {
                    SelectQuery grandchild(std::allocator_arg, Allocator(memory), "Detail");
                    grandchild.hard_limit(1).limit(2);
                    SelectQuery child(std::allocator_arg, Allocator(memory), "Line");
                    child.hard_limit(20000).offset(7).child_enhancement(grandchild);
                    if (nested != "unlimited") {
                        child.limit(nested == "zero" ? 0 : nested == "ordinary" ? 10001 : 30000);
                    }
                    SelectQuery query(std::allocator_arg, Allocator(memory), "Order");
                    query.hard_limit(ceiling)
                        .offset(2)
                        .relation("implicit")
                        .relation_query("lines", child)
                        .child_enhancement(child)
                        .object_group_by("owner", "owner_id", child);
                    if (outer != "unlimited") {
                        query.limit(outer == "zero" ? 0 : ceiling + 1);
                    }
                    auto before = debug_string(memory, query);
                    char digits[20];
                    auto end = std::to_chars(digits, digits + sizeof(digits), ceiling).ptr;
                    String id("outer_", memory);
                    id.append(digits, end);
                    id += '/';
                    id += outer;
                    id += "/nested_";
                    id += nested;
                    Json::Object row(memory);
                    row.emplace("id", Json(memory, id));
                    row.emplace("before", Json(memory, before));
                    try {
                        row.emplace("value",
                                    Json(memory, debug_string(memory, query.prepare_for_list())));
                        row.emplace("error", Json(memory));
                    } catch (const std::invalid_argument& error) {
                        row.emplace("value", Json(memory));
                        row.emplace("error", Json(memory, error.what()));
                    }
                    row.emplace("source_unchanged",
                                Json(memory, before == debug_string(memory, query)));
                    values.emplace_back(Json(memory, std::move(row)));
                }
            }
        }
        std::cout << Json(memory, std::move(values)).dump(memory) << '\n';
    }
}
