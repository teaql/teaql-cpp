#include <cpp_native_metadata.hpp>
#include <iostream>

using namespace teaql;
using namespace cpp_native_metadata;

namespace {
template <class T, class F>
Json observe(Memory r, std::string_view id, const ExpressionEvaluation<T>& result, F&& encode) {
    auto out = detail::model_json(r);
    detail::model_put(out, "id", id);
    detail::model_put(out, "ok", result.isOk());
    if (result.isOk()) {
        detail::model_put(out, "value", result.value() ? encode(*result.value()) : Json(r));
        detail::model_put(out, "wire", Json(r));
        detail::model_put(out, "human", Json(r));
    } else {
        detail::model_put(out, "value", Json(r));
        detail::model_put(out, "wire", result.error().to_wire(r).to_json(r));
        detail::model_put(out, "human", result.error().to_string(r));
    }
    return out;
}

School school(Memory r, std::size_t state) {
    Record fields(r);
    fields.emplace(String("id", r), Value(r, std::uint64_t(7)));
    fields.emplace(String("version", r), Value(r, std::int64_t(1)));
    if (state != 0) {
        fields.emplace(String("optional_rank", r),
                       state == 1 ? Value(r) : Value(r, std::int64_t(9)));
    }
    if (state == 1) {
        fields.emplace(String("advisor", r), Value(r));
    }
    auto decoded = School::from_compact_row(
        r, CompactRow(std::allocator_arg, Allocator(r), std::move(fields)));
    if (!decoded) {
        throw std::runtime_error("Decode the profile fixture through its generated model");
    }
    return std::move(decoded).value();
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    Json::Array cases(r);
    auto optional_integer = [r](const std::optional<std::int64_t>& value) {
        return value ? Json(r, *value) : Json(r);
    };
    for (std::size_t state = 0; state < 3; ++state) {
        auto& entity = user_context->make<School>(school(r, state));
        auto result = E::school(entity).getOptionalRank().tryEval();
        cases.emplace_back(observe(r,
                                   state == 0   ? "field/missing"
                                   : state == 1 ? "field/null"
                                                : "field/value",
                                   result,
                                   optional_integer));
    }
    auto& entity = user_context->make<School>(school(r, 0));
    auto forward = E::school(entity).getPlatform().getName().tryEval();
    cases.emplace_back(observe(r, "forward/missing/name", forward, [r](const String& value) {
        return Json(r, value);
    }));
    auto& null_advisor = user_context->make<School>(school(r, 1));
    auto advisor = E::school(null_advisor).getAdvisor().tryEval();
    cases.emplace_back(
        observe(r, "forward/null", advisor, [r](const EntityBorrow<Specialist>& value) {
            return Json(r, value.get().id());
        }));
    Record fields(r);
    fields.emplace(String("id", r), Value(r, std::uint64_t(1)));
    fields.emplace(String("version", r), Value(r, std::int64_t(1)));
    auto decoded = Platform::from_compact_row(
        r, CompactRow(std::allocator_arg, Allocator(r), std::move(fields)));
    if (!decoded) {
        throw std::runtime_error("Decode the actual generated Platform");
    }
    auto& platform = user_context->make<Platform>(std::move(decoded).value());
    auto child = E::platform(platform).getSchoolList().first().getOptionalRank().tryEval();
    cases.emplace_back(observe(r, "list/missing/first/field", child, optional_integer));
    auto out = detail::model_json(r);
    auto profile = generatedJsonFieldNamingProfile();
    detail::model_put(out,
                      "profile",
                      profile == JsonFieldNamingProfile::CamelCase   ? "CamelCase"
                      : profile == JsonFieldNamingProfile::SnakeCase ? "SnakeCase"
                                                                     : "PascalCase");
    detail::model_put(out, "cases", cases);
    std::cout << out.dump(r) << '\n';
}
