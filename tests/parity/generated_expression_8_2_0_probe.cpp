#include <cpp_native_metadata.hpp>
#include <iostream>

using namespace teaql;
using namespace cpp_native_metadata;

namespace {
template <class T>
Json optional_json(Memory r, const std::optional<T>& value) {
    return value ? Json(r, *value) : Json(r);
}

Json good(Memory r, Json value) {
    auto out = detail::model_json(r);
    detail::model_put(out, "ok", true);
    detail::model_put(out, "value", std::move(value));
    detail::model_put(out, "wire", Json(r));
    detail::model_put(out, "human", Json(r));
    return out;
}

Json diagnostic(Memory r, const NotLoadedDiagnostic& error) {
    auto out = detail::model_json(r);
    detail::model_put(out, "ok", false);
    detail::model_put(out, "value", Json(r));
    detail::model_put(out, "wire", error.to_wire(r).to_json(r));
    detail::model_put(out, "human", error.to_string(r));
    return out;
}

template <class F>
Json caught(Memory r, F&& function) {
    auto out = detail::model_json(r);
    try {
        detail::model_put(out, "value", function());
        detail::model_put(out, "error", Json(r));
    } catch (const ExpressionLogicError& error) {
        detail::model_put(out, "value", Json(r));
        detail::model_put(out, "error", std::string_view(error.what()));
    } catch (const std::logic_error& error) {
        detail::model_put(out, "value", Json(r));
        detail::model_put(out, "error", std::string_view(error.what()));
    }
    return out;
}

template <class F>
void number(Memory r, Json::Array& values, std::string_view id, F&& make) {
    auto result = make().tryEval();
    auto out = detail::model_json(r);
    detail::model_put(out, "id", id);
    detail::model_put(out,
                      "try",
                      result.isOk() ? good(r, optional_json(r, result.value()))
                                    : diagnostic(r, result.error()));
    Json::Array terminals(r);
    for (auto call : {std::string_view("eval()"),
                      std::string_view("unwrap()"),
                      std::string_view("orIfNull(<fallback>)"),
                      std::string_view("orElseIfNull(<fallback>)"),
                      std::string_view("orDefaultIfNull()")}) {
        int callbacks = 0;
        auto outcome = caught(r, [&]() -> Json {
            if (call == "eval()") {
                return optional_json(r, make().eval());
            }
            if (call == "unwrap()") {
                return Json(r, make().unwrap());
            }
            if (call == "orIfNull(<fallback>)") {
                return Json(r, make().orIfNull(9));
            }
            if (call == "orElseIfNull(<fallback>)") {
                return Json(r, make().orElseIfNull([&] {
                    ++callbacks;
                    return std::int64_t(9);
                }));
            }
            return Json(r, make().orDefaultIfNull());
        });
        auto row = detail::model_json(r);
        detail::model_put(row, "call", call);
        detail::model_put(row, "callbacks", callbacks);
        detail::model_put(row, "outcome", std::move(outcome));
        terminals.emplace_back(std::move(row));
    }
    detail::model_put(out, "terminals", terminals);
    values.emplace_back(std::move(out));
}

template <class F>
void entity(Memory r, Json::Array& values, std::string_view id, F&& make) {
    auto result = make().tryEval();
    auto out = detail::model_json(r);
    detail::model_put(out, "id", id);
    detail::model_put(out,
                      "try",
                      result.isOk()
                          ? good(r, result.value() ? Json(r, result.value()->get().id()) : Json(r))
                          : diagnostic(r, result.error()));
    detail::model_put(out, "eval", caught(r, [&] {
                          auto value = make().eval();
                          return value ? Json(r, value->get().id()) : Json(r);
                      }));
    detail::model_put(out, "unwrap", caught(r, [&] {
                          return Json(r, make().unwrap().get().id());
                      }));
    values.emplace_back(std::move(out));
}

template <class F>
void list(Memory r, Json::Array& values, std::string_view id, F&& make) {
    auto result = make().tryEval();
    auto size = make().size().tryEval();
    auto out = detail::model_json(r);
    detail::model_put(out, "id", id);
    detail::model_put(out,
                      "try",
                      result.isOk()
                          ? good(r, result.value() ? Json(r, result.value()->get().len()) : Json(r))
                          : diagnostic(r, result.error()));
    detail::model_put(out,
                      "size",
                      size.isOk() ? good(r, optional_json(r, size.value()))
                                  : diagnostic(r, size.error()));
    detail::model_put(out, "eval", caught(r, [&] {
                          auto value = make().eval();
                          return value ? Json(r, value->get().len()) : Json(r);
                      }));
    detail::model_put(out, "unwrap", caught(r, [&] {
                          return Json(r, make().unwrap().get().len());
                      }));
    values.emplace_back(std::move(out));
    String first_id(id, r);
    first_id += "/first/rank";
    String second_id(id, r);
    second_id += "/get1/rank";
    String distant_id(id, r);
    distant_id += "/get9/rank";
    number(r, values, first_id, [&] {
        return make().first().getRank();
    });
    number(r, values, second_id, [&] {
        return make().get(1).getRank();
    });
    number(r, values, distant_id, [&] {
        return make().get(9).getRank();
    });
}

School school(Memory r, std::uint64_t id, bool loaded) {
    Record fields(r);
    fields.emplace(String("id", r), Value(r, id));
    fields.emplace(String("version", r), Value(r, std::int64_t(1)));
    if (loaded) {
        fields.emplace(String("rank", r), Value(r, std::int64_t(id)));
    }
    auto decoded = School::from_compact_row(
        r, CompactRow(std::allocator_arg, Allocator(r), std::move(fields)));
    if (!decoded) {
        throw std::runtime_error("The real generated School must decode");
    }
    return std::move(decoded).value();
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    Json::Array values(r);
    using Integer = RuntimeExpression<std::int64_t>;
    auto profile = generatedJsonFieldNamingProfile();
    number(r, values, "scalar/value", [&] {
        return Integer::value(r, 7).with_default_path(profile);
    });
    number(r, values, "scalar/null", [&] {
        return Integer::null(r).with_default_path(profile);
    });
    number(r, values, "scalar/missing", [&] {
        return Integer::not_loaded(r, "scalar_field", "a deliberately lossy path")
            .with_default_path(profile);
    });
    auto& loaded = user_context->make<School>(school(r, 7, true));
    auto& missing = user_context->make<School>(school(r, 8, false));
    number(r, values, "root/loaded/rank", [&] {
        return E::school(loaded).getRank();
    });
    number(r, values, "root/missing/rank", [&] {
        return E::school(missing).getRank();
    });
    using EntityBase = RuntimeExpression<EntityBorrow<School>>;
    entity(r, values, "entity/value", [&] {
        return SchoolExpression(entity_expression(loaded));
    });
    entity(r, values, "entity/null", [&] {
        return SchoolExpression(EntityBase::null(r));
    });
    entity(r, values, "entity/missing", [&] {
        return SchoolExpression(EntityBase::not_loaded(r, "school", "discarded"));
    });
    auto& owner = user_context->make<Platform>();
    auto& data = owner.schoolList();
    data.data.emplace_back(school(r, 7, true));
    data.data.emplace_back(school(r, 11, true));
    data.loaded();
    auto& empty_owner = user_context->make<Platform>();
    empty_owner.schoolList().loaded();
    using ListBase = RuntimeExpression<EntityListBorrow<School>>;
    list(r, values, "list/value", [&] {
        return SchoolListExpression(
            ListBase::value(r, EntityListBorrow<School>(EntityBorrow<Platform>(owner), data)));
    });
    list(r, values, "list/empty", [&] {
        return SchoolListExpression(
            ListBase::value(r,
                            EntityListBorrow<School>(EntityBorrow<Platform>(empty_owner),
                                                     empty_owner.schoolList())));
    });
    list(r, values, "list/null", [&] {
        return SchoolListExpression(ListBase::null(r));
    });
    list(r, values, "list/missing", [&] {
        return SchoolListExpression(ListBase::not_loaded(r, "school_list", "discarded"));
    });
    std::cout << Json(r, values).dump(r) << '\n';
}
