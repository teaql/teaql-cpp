#include <teaql/runtime/context.hpp>
#include <teaql/runtime/id.hpp>
#include <teaql/runtime/registry.hpp>
#include <teaql/core/detail/model_json.hpp>
#include "fixture_value.hpp"
#include <iostream>
#include <limits>

using namespace teaql;

struct FixtureIds final : InternalIdGenerator {
    using allocator_type = Allocator;
    String mode;
    std::uint64_t seed;
    AtomicCounterIdGenerator counter;
    mutable Vector<String> calls;
    mutable std::pmr::map<String, std::uint64_t, std::less<>> counters;

    FixtureIds(std::allocator_arg_t,
               Allocator allocator,
               std::string_view name,
               std::uint64_t start)
        : mode(name, allocator.resource()), seed(start),
          counter(std::allocator_arg, allocator, start), calls(allocator.resource()),
          counters(std::less<>{}, allocator.resource()) {}

    Result<std::uint64_t, RuntimeError> generate_id(Memory memory,
                                                    std::string_view entity) const override {
        using R = Result<std::uint64_t, RuntimeError>;
        calls.emplace_back(entity);
        if (mode == "fixed") {
            return R::ok(memory, seed);
        }
        if (mode == "error") {
            return R::err(memory,
                          RuntimeError::id_generation(memory, "configured failure: canary 学校"));
        }
        if (mode == "counter") {
            return counter.generate_id(memory, entity);
        }
        if (mode == "family") {
            auto& value =
                counters.try_emplace(String(entity, counters.get_allocator().resource()), seed)
                    .first->second;
            if (value == UINT64_MAX) {
                return R::err(memory,
                              RuntimeError::id_generation(memory, "family counter exhausted"));
            }
            return R::ok(memory, ++value);
        }
        throw std::invalid_argument("Invalid configured ID fixture mode");
    }
};

static void metadata(UserContext& user_context, std::string_view mode, std::string_view root) {
    auto memory = user_context.memory_resource();
    auto& store = user_context.make<InMemoryMetadataStore>();
    EntityDescriptor base(std::allocator_arg, Allocator(memory), root);
    base.property("id", DataType::U64).id();
    EntityDescriptor middle(std::allocator_arg, Allocator(memory), "Academy");
    middle.inherits(base);
    EntityDescriptor leaf(std::allocator_arg, Allocator(memory), "TrainingAcademy");
    leaf.inherits(middle);
    if (mode == "all") {
        store.register_entity(std::move(base));
        store.register_entity(std::move(middle));
    }
    store.register_entity(std::move(leaf));
    user_context.set_metadata(user_context, store);
}

template <class T>
static Json encode(Memory memory, const Result<T, RuntimeError>& value) {
    auto result = detail::model_json(memory);
    detail::model_put(result, "ok", bool(value));
    if (!value) {
        detail::model_put(result, "error", value.error().to_string(memory));
    } else if constexpr (std::same_as<T, std::optional<std::uint64_t>>) {
        detail::model_put(
            result, "value", value.value() ? Json(memory, *value.value()) : Json(memory));
    } else {
        detail::model_put(result, "value", value.value());
    }
    return result;
}

static Json observe(GlobalContext& global, UserContext& user_context, const Json& input) {
    auto memory = user_context.memory_resource();
    auto mode = text(field(input, "mode"));
    auto metadata_mode = text(field(input, "metadata"));
    if (metadata_mode != "none") {
        metadata(user_context, metadata_mode, "School");
    }
    auto& ids =
        user_context.make<FixtureIds>(mode, std::get<std::uint64_t>(field(input, "seed").data));
    if (mode != "none") {
        user_context.set_internal_id_generator(user_context, ids);
    }
    Json::Array steps(memory);
    for (const auto& action : std::get<Json::Array>(field(input, "actions").data)) {
        auto op = text(field(action, "op"));
        Json result(memory);
        if (op == "generate") {
            result = encode(memory, user_context.generate_id(text(field(action, "entity"))));
        } else if (op == "next") {
            result = encode(memory, user_context.next_id(text(field(action, "entity"))));
        } else if (op == "metadata") {
            metadata(user_context, "all", text(field(action, "root")));
            result = detail::model_json(memory);
            detail::model_put(result, "changed_metadata", true);
        } else {
            throw std::invalid_argument("Invalid Context ID fixture operation");
        }
        Json::Array calls(memory);
        for (const auto& name : ids.calls) {
            calls.emplace_back(name);
        }
        auto step = detail::model_json(memory);
        detail::model_put(step, "result", std::move(result));
        detail::model_put(step, "calls", Json(memory, calls));
        steps.emplace_back(std::move(step));
    }
    auto other_user_context = global.make_user_context();
    auto output = detail::model_json(memory);
    detail::model_put(output, "id", field(input, "id"));
    detail::model_put(output, "steps", Json(memory, steps));
    detail::model_put(
        output, "fallback_after", encode(memory, other_user_context->next_id("Fallback")));
    return output;
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    std::string line;
    while (std::getline(std::cin, line)) {
        auto user_context = global.make_user_context();
        auto input = Json::parse(user_context->memory_resource(), line);
        if (!input) {
            return 2;
        }
        std::cout
            << observe(global, *user_context, input.value()).dump(user_context->memory_resource())
            << '\n';
    }
}
