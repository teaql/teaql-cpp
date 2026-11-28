#include <iostream>
#include <map>
#include <memory_resource>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#if defined(TEAQL_EVAL_LOCATION_MODULE)
import teaql_core;
#else
#include <teaql/core/eval_location.hpp>
#include <teaql/memory/arena.hpp>
#endif

using namespace teaql;

namespace {
Json record(Memory r) {
    Json out(r);
    out.data.emplace<Json::Object>(r);
    return out;
}

template <class T>
void put(Json& out, std::string_view key, T&& value) {
    auto r = out.memory_resource();
    std::get<Json::Object>(out.data).emplace(String(key, r), Json(r, std::forward<T>(value)));
}

ExpressionPath path(Memory r, std::size_t which) {
    auto root = ExpressionPath::root(r, "E::node(<root>)");
    switch (which) {
    case 0:
        return ExpressionPath(std::allocator_arg, Allocator(r));
    case 1:
        return root;
    case 2:
        return root.member("school_type").member("user_url");
    case 3:
        return root.member_as("school_type", "readSchoolType");
    case 4:
        return root.member_as("a~/b.c", "safeField").element(2);
    case 5:
        return root.member("ß_key").member("").member("é_name");
    case 6: {
        auto p = root.member("root_field");
        for (std::size_t i = 0; i < 12; ++i) {
            p = p.element(i);
        }
        return p;
    }
    case 7:
        return root.member("order_items").element(0).member("unit_price");
    case 8:
        return root.element(4'294'967'295);
    case 9:
        return root.member("order_items").first().member_as("school_type", "readType");
    case 10: {
        auto p = root.member("parent");
        p.mark_missing();
        p = p.member("parent").member("user_url");
        p.mark_missing();
        return p;
    }
    case 11: {
        auto p = root.element(12);
        p.mark_missing();
        return p.member("name");
    }
    case 12: {
        auto p = root.member("order_items");
        p.mark_missing();
        return p.operation("size()");
    }
    case 13:
        return root.member("unmarked").element(2).member("leaf");
    case 14: {
        auto p = root.operation("size()");
        p.mark_missing();
        return p.member("leaf");
    }
    case 15:
        return root.member("items[2].name").member("a/b~c");
    case 16: {
        ExpressionPath p(std::allocator_arg, Allocator(r));
        p.mark_missing();
        return p.member("after_empty");
    }
    case 17: {
        auto p = root.member("first_missing");
        p.mark_missing();
        p = p.first().operation("size()").member("later_missing");
        p.mark_missing();
        return p;
    }
    default:
        throw std::invalid_argument("Unknown fixed path case");
    }
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    Arena arena(4096, std::pmr::new_delete_resource());
    Memory r = &arena;
    Json::Array observations(r);
    for (std::size_t which = 0; which < 18; ++which) {
        auto original = path(r, which);
        auto marked = detail::clone_in(r, original);
        marked.mark_missing();
        for (auto phase : {std::string_view("original"), std::string_view("marked")}) {
            const auto& p = phase == "original" ? original : marked;
            for (auto [name, profile] : {std::pair{"camelCase", JsonFieldNamingProfile::CamelCase},
                                         {"snake_case", JsonFieldNamingProfile::SnakeCase},
                                         {"PascalCase", JsonFieldNamingProfile::PascalCase}}) {
                for (auto mode : {std::string_view("path"), std::string_view("direct")}) {
                    auto diagnostic =
                        mode == "path"
                            ? NotLoadedDiagnostic::from_path(r, p, "fallback_member", "eval()")
                            : NotLoadedDiagnostic(std::allocator_arg,
                                                  Allocator(r),
                                                  p.location(r),
                                                  "fallback_member");
                    diagnostic.with_profile(profile);
                    auto out = record(r);
                    auto id = String(std::to_string(which), r);
                    id += '/';
                    id += phase;
                    id += '/';
                    id += name;
                    id += '/';
                    id += mode;
                    put(out, "id", id);
                    put(out, "modelPath", p.location(r).model_path(r));
                    put(out, "failurePath", p.failure_location(r).model_path(r));
                    put(out,
                        "missingMember",
                        p.missing_member() ? Json(r, *p.missing_member()) : Json(r));
                    put(out, "original", p.render(r, false));
                    put(out, "broken", p.render(r, true));
                    put(out, "sibling", original.render(r, true));
                    put(out, "human", diagnostic.to_string(r));
                    put(out, "wire", diagnostic.to_wire(r).to_json(r));
                    put(out,
                        "overrideWire",
                        diagnostic.to_wire_with(r, JsonFieldNamingProfile::SnakeCase).to_json(r));
                    observations.emplace_back(std::move(out));
                }
            }
        }
    }
    std::cout << Json(r, observations).dump(r) << '\n';
}
