#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/core/detail/model_json.hpp>
#include "../parity/fixture_value.hpp"
#include <atomic>
#include <iostream>
#include <thread>

namespace {
std::string_view option(const Json& input, std::string_view name, std::string_view fallback = {}) {
    const auto* value = optional(input, name);
    return value && !std::holds_alternative<std::monostate>(value->data) ? text(*value) : fallback;
}

RuntimeLoggingOptions options(Memory memory, const Json& input) {
    RuntimeLoggingOptions result(std::allocator_arg, Allocator(memory));
    for (auto [key, target] : {std::pair{"log_name", &result.log_name},
                               {"log_format", &result.log_format},
                               {"working_directory", &result.working_directory}}) {
        if (const auto* value = optional(input, key);
            value && !std::holds_alternative<std::monostate>(value->data)) {
            target->emplace(text(*value), memory);
        }
    }
    if (const auto* models = optional(input, "model_names")) {
        for (const auto& model : std::get<Json::Array>(models->data)) {
            result.model_names.emplace_back(text(model));
        }
    }
    if (const auto* environment = optional(input, "environment");
        environment && !std::holds_alternative<std::monostate>(environment->data)) {
        result.environment.emplace(memory);
        for (const auto& [key, value] : std::get<Json::Object>(environment->data)) {
            result.environment->emplace(String(key, memory), String(text(value), memory));
        }
    }
    return result;
}

Json run(GlobalContext& global, const Json& input) {
    auto memory = global.memory_resource();
    auto result = detail::model_json(memory);
    if (option(input, "mode") == "size") {
        auto size = parse_log_size(memory, text(field(input, "value")));
        detail::model_put(result, "ok", bool(size));
        if (size) {
            detail::model_put(result, "value", size.value());
        }
        return result;
    }
    auto configuration = options(memory, input);
    try {
        auto& logger = global.make_resource<RuntimeLogger>(configuration);
        detail::model_put(result, "ok", true);
        detail::model_put(result, "name", logger.log_name);
        detail::model_put(result, "format", logger.log_format);
        detail::model_put(result, "path", logger.path ? Json(memory, *logger.path) : Json(memory));
        detail::model_put(result, "max_size", logger.max_size);
        detail::model_put(result, "max_files", logger.max_files);
        Json::Array outcomes(memory);
        if (const auto* writes = optional(input, "writes")) {
            for (const auto& write : std::get<Json::Array>(writes->data)) {
                const auto* fields = optional(write, "fields");
                Json empty(memory);
                outcomes.emplace_back(logger.write(memory,
                                                   option(write, "level", "INFO"),
                                                   option(write, "event", "probe.event"),
                                                   option(write, "message", "Safe probe"),
                                                   fields ? *fields : empty));
            }
        }
        if (option(input, "mode") == "threads") {
            std::atomic<unsigned> failed = 0;
            auto count = detail::model_integer<unsigned>(field(input, "count"), "count");
            Vector<std::jthread> workers(memory);
            for (unsigned worker = 0; worker < 4; ++worker) {
                workers.emplace_back([&, worker] {
                    GlobalContext local;
                    auto scratch = local.memory_resource();
                    for (unsigned index = 0; index < count; ++index) {
                        auto fields = detail::model_json(scratch);
                        detail::model_put(fields, "worker", worker);
                        detail::model_put(fields, "index", index);
                        if (!logger.write(
                                scratch, "INFO", "parallel.event", "Safe probe", fields)) {
                            ++failed;
                        }
                    }
                });
            }
            workers.clear();
            detail::model_put(result, "failed", failed.load());
        }
        detail::model_put(result, "writes", std::move(outcomes));
    } catch (const RuntimeLoggingError& error) {
        detail::model_put(result, "ok", false);
        detail::model_put(result, "error", std::string_view(error.what()));
    }
    return result;
}
}

int main() {
    try {
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
        GlobalContext global;
        std::string line;
        std::getline(std::cin, line);
        auto input = Json::parse(global.memory_resource(), line);
        if (!input) {
            throw std::invalid_argument("A JSON probe input is required");
        }
        auto result = run(global, *input);
        std::cout << "TEAQL_PROBE_RESULT " << result.dump(global.memory_resource()) << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
