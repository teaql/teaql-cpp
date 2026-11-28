#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/core/detail/model_json.hpp>
#include "../parity/fixture_value.hpp"
#include <filesystem>
#include <iostream>

namespace {
std::string_view option(const Json& input, std::string_view key, std::string_view fallback = {}) {
    auto* value = optional(input, key);
    return value ? text(*value) : fallback;
}

RuntimeLoggingOptions options(Memory memory, const Json& input) {
    RuntimeLoggingOptions result(std::allocator_arg, Allocator(memory));
    for (auto [key, target] : {std::pair{"log_name", &result.log_name},
                               {"log_format", &result.log_format},
                               {"working_directory", &result.working_directory}}) {
        if (auto* value = optional(input, key);
            value && !std::holds_alternative<std::monostate>(value->data)) {
            target->emplace(text(*value), memory);
        }
    }
    if (auto* values = optional(input, "model_names")) {
        for (const auto& value : std::get<Json::Array>(values->data)) {
            result.model_names.emplace_back(text(value));
        }
    }
    if (auto* values = optional(input, "environment");
        values && !std::holds_alternative<std::monostate>(values->data)) {
        result.environment.emplace(memory);
        for (const auto& [key, value] : std::get<Json::Object>(values->data)) {
            result.environment->emplace(String(key, memory), String(text(value), memory));
        }
    }
    return result;
}

Json snapshot(Memory memory, const RuntimeLogger& logger) {
    auto result = detail::model_json(memory);
    detail::model_put(result, "name", logger.log_name);
    detail::model_put(result, "format", logger.log_format);
    detail::model_put(result, "path", logger.path ? Json(memory, *logger.path) : Json(memory));
    detail::model_put(result, "max_size", logger.max_size);
    detail::model_put(result, "max_files", logger.max_files);
    return result;
}

Json run(GlobalContext& global, const Json& input) {
    auto memory = global.memory_resource();
    auto result = detail::model_json(memory);
    auto configuration = options(memory, input);
    try {
        auto& logger = global.make_resource<RuntimeLogger>(configuration);
        detail::model_put(result, "ok", true);
        detail::model_put(result, "initial", snapshot(memory, logger));
        Json::Array steps(memory);
        for (const auto& action : std::get<Json::Array>(field(input, "actions").data)) {
            auto op = text(field(action, "op"));
            std::optional<bool> written;
            if (op == "name") {
                logger.set_log_name(text(field(action, "value")));
            } else if (op == "format") {
                logger.set_log_format(text(field(action, "value")));
            } else if (op == "path") {
                const auto& value = field(action, "value");
                logger.set_path(std::holds_alternative<std::monostate>(value.data)
                                    ? std::nullopt
                                    : std::optional(text(value)));
            } else if (op == "size") {
                logger.set_max_size(
                    detail::model_integer<std::uint64_t>(field(action, "value"), "value"));
            } else if (op == "files") {
                logger.set_max_files(
                    detail::model_integer<std::uint32_t>(field(action, "value"), "value"));
            } else if (op == "write") {
                const auto* fields = optional(action, "fields");
                Json empty(memory);
                written = logger.write(memory,
                                       option(action, "level", "INFO"),
                                       option(action, "event", "probe.event"),
                                       option(action, "message", "Safe probe"),
                                       fields ? *fields : empty);
            } else if (op != "snapshot") {
                throw std::invalid_argument("Unknown admitted action");
            }
            auto step = detail::model_json(memory);
            detail::model_put(step, "op", op);
            detail::model_put(step, "snapshot", snapshot(memory, logger));
            if (written) {
                detail::model_put(step, "written", *written);
            }
            steps.emplace_back(std::move(step));
        }
        detail::model_put(result, "steps", std::move(steps));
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
        auto memory = global.memory_resource();
        std::string line;
        std::getline(std::cin, line);
        auto input = Json::parse(memory, line);
        if (!input) {
            throw std::invalid_argument("An admitted JSON observer input is required");
        }
        auto result = run(global, *input);
        detail::model_put(
            result, "root", std::string_view(std::filesystem::current_path().native()));
        std::cout << "TEAQL_PROBE_RESULT " << result.dump(memory) << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
