#include <cpp_sample_workflows_state_8_2_0.hpp>
namespace domain = cpp_sample_workflows_state_8_2_0;
#include <cstdlib>
#include <fstream>
#include "fixture_value.hpp"
#include <iostream>

static Json observe(UserContext& user_context, const Json& input) {
    auto r = user_context.memory_resource();
    auto scale_name = text(field(input, "scale"));
    auto scale = scale_name == "Tiny"    ? SampleDataScale::Tiny
                 : scale_name == "Small" ? SampleDataScale::Small
                                         : SampleDataScale::Medium;
    auto& state = user_context.make<domain::SampleDataState>(
        SampleDataPlan{scale, std::get<std::uint64_t>(field(input, "seed").data)});
    for (const auto& item : std::get<Json::Array>(field(input, "references").data)) {
        const auto& pair = std::get<Json::Array>(item.data);
        state.addReference(text(pair[0]), std::get<std::uint64_t>(pair[1].data));
    }
    for (const auto& item : std::get<Json::Array>(field(input, "generated").data)) {
        state.recordGenerated(text(item));
    }
    for (const auto& item : std::get<Json::Array>(field(input, "skipped").data)) {
        const auto& pair = std::get<Json::Array>(item.data);
        state.recordSkipped(text(pair[0]), text(pair[1]));
    }
    Json::Array picks(r);
    for (const auto& item : std::get<Json::Array>(field(input, "picks").data)) {
        auto entity = text(field(item, "entity"));
        auto salt = std::get<std::uint64_t>(field(item, "salt").data);
        std::pmr::unordered_set<std::uint64_t> used(r);
        for (const auto& id : std::get<Json::Array>(field(item, "used").data)) {
            used.insert(std::get<std::uint64_t>(id.data));
        }
        auto out = detail::model_json(r);
        Json::Array ids(r);
        for (auto id : state.ids(entity)) {
            ids.emplace_back(id);
        }
        detail::model_put(out, "ids", ids);
        auto chosen = state.pickId(entity, salt);
        auto unused = state.pickUnusedId(entity, salt, used);
        detail::model_put(out, "pick", chosen ? Json(r, *chosen) : Json(r));
        detail::model_put(out, "unused", unused ? Json(r, *unused) : Json(r));
        picks.emplace_back(std::move(out));
    }
    auto references = detail::model_json(r);
    for (const auto& [entity, ids] : state.references) {
        Json::Array values(r);
        for (auto id : ids) {
            values.emplace_back(id);
        }
        detail::model_put(references, entity, values);
    }
    auto plan_seed = state.plan.seed;
    auto actual_scale = state.plan.scale == SampleDataScale::Tiny    ? "Tiny"
                        : state.plan.scale == SampleDataScale::Small ? "Small"
                                                                     : "Medium";
    auto report = std::move(state).intoReport();
    auto generated = detail::model_json(r);
    Json::Array skipped(r), conversions(r);
    for (const auto& [entity, count] : report.generated) {
        detail::model_put(generated, entity, count);
    }
    for (const auto& entry : report.skipped) {
        auto out = detail::model_json(r);
        detail::model_put(out, "entity", entry.entity);
        detail::model_put(out, "reason", entry.reason);
        skipped.emplace_back(std::move(out));
    }
    for (const auto& item : std::get<Json::Array>(field(input, "values").data)) {
        if (std::holds_alternative<std::monostate>(item.data)) {
            conversions.emplace_back(sample_reference_id(nullptr));
        } else {
            auto converted = value(r, item);
            conversions.emplace_back(sample_reference_id(&converted));
        }
    }
    auto out = detail::model_json(r);
    detail::model_put(out, "scale", actual_scale);
    detail::model_put(out, "seed", plan_seed);
    detail::model_put(out, "references", references);
    detail::model_put(out, "picks", picks);
    detail::model_put(out, "generated", generated);
    detail::model_put(out, "skipped", skipped);
    detail::model_put(out, "converted", conversions);
    return out;
}

int main() {
    static_assert(std::same_as<domain::SampleDataState, teaql::SampleDataState>);
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext input_global;
        auto r = input_global.memory_resource();
        const auto* path = std::getenv("TEAQL_SAMPLE_WORKFLOWS_CASES");
        if (!path) {
            throw std::runtime_error("Require complete current state inputs");
        }
        std::ifstream stream(path, std::ios::binary);
        String input(r);
        input.assign(std::istreambuf_iterator<char>(stream), {});
        auto corpus = Json::parse(r, input);
        if (!corpus || text(field(*corpus, "schema")) != "teaql.cpp.sample_workflows_cases.v1") {
            throw std::runtime_error("Invalid current sample state corpus");
        }
        auto small = domain::SampleDataPlan::small();
        auto default_plan = detail::model_json(r);
        detail::model_put(default_plan,
                          "scale",
                          small.scale == SampleDataScale::Tiny    ? "Tiny"
                          : small.scale == SampleDataScale::Small ? "Small"
                                                                  : "Medium");
        detail::model_put(default_plan, "seed", small.seed);
        std::cout << "{\"input\":" << Json(r, input).dump(r)
                  << ",\"scope\":\"state\",\"default_plan\":" << default_plan.dump(r)
                  << ",\"cases\":[";
        bool first = true;
        for (const auto& fixture : std::get<Json::Array>(field(*corpus, "cases").data)) {
            if (text(field(fixture, "kind")) != "state") {
                continue;
            }
            if (!first) {
                std::cout << ',';
            }
            first = false;
            GlobalContext global;
            auto destination = global.memory_resource();
            auto user_context = global.make_user_context();
            Json retained(destination);
            {
                auto local = observe(*user_context, field(fixture, "input"));
                retained = Json(destination, local);
            }
            user_context.reset();
            if (global.live_user_bytes() != 0) {
                throw std::logic_error("Sample state retained User Context memory");
            }
            auto record = detail::model_json(destination);
            detail::model_put(record, "id", Json(destination, field(fixture, "id")));
            detail::model_put(record, "value", std::move(retained));
            std::cout << record.dump(destination);
        }
        std::cout << "]}\n";
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
