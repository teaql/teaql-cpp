#include <teaql/runtime/context.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/core/detail/model_json.hpp>
#include "../parity/fixture_value.hpp"
#include <cstdlib>
#include <filesystem>
#include <iostream>

namespace {
RuntimeLoggingOptions options(Memory memory, const Json& action) {
    RuntimeLoggingOptions result(std::allocator_arg, Allocator(memory));
    result.environment.emplace(memory);
    result.environment->emplace(String("TEAQL_LOG_ENDPOINT", memory),
                                String(text(field(action, "endpoint")), memory));
    if (auto* format = optional(action, "format")) {
        result.log_format.emplace(text(*format), memory);
    }
    return result;
}
}

int main() {
    try {
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
        GlobalContext global;
        auto memory = global.memory_resource();
        std::string input_line;
        std::getline(std::cin, input_line);
        auto input = Json::parse(memory, input_line);
        if (!input) {
            throw std::invalid_argument("An admitted Context observer input is required");
        }
        std::pmr::map<String, std::unique_ptr<UserContext>, std::less<>> contexts(memory);
        std::pmr::map<String, RuntimeLogger*, std::less<>> loggers(memory);
        Json::Array steps(memory);
        for (const auto& action : std::get<Json::Array>(field(*input, "actions").data)) {
            auto op = text(field(action, "op"));
            bool ok = true;
            try {
                if (op == "default") {
                    contexts.insert_or_assign(String(text(field(action, "id")), memory),
                                              global.make_user_context());
                } else if (op == "logger") {
                    auto configuration = options(memory, action);
                    loggers.insert_or_assign(String(text(field(action, "id")), memory),
                                             &global.make_resource<RuntimeLogger>(configuration));
                } else if (op == "injected") {
                    auto found = loggers.find(text(field(action, "logger")));
                    if (found == loggers.end()) {
                        throw std::invalid_argument("An admitted injected logger is required");
                    }
                    contexts.insert_or_assign(String(text(field(action, "id")), memory),
                                              global.make_user_context(*found->second));
                } else if (op == "scoped") {
                    auto configuration = options(memory, action);
                    contexts.insert_or_assign(String(text(field(action, "id")), memory),
                                              global.make_user_context(configuration));
                } else if (op == "close") {
                    auto found = contexts.find(text(field(action, "id")));
                    ok = found != contexts.end();
                    if (found != contexts.end()) {
                        contexts.erase(found);
                    }
                } else if (op == "env") {
                    auto name = String(text(field(action, "name")), memory);
                    const auto& value = field(action, "value");
                    if (std::holds_alternative<std::monostate>(value.data)) {
                        unsetenv(name.c_str());
                    } else {
                        auto contents = String(text(value), memory);
                        setenv(name.c_str(), contents.c_str(), 1);
                    }
                } else if (op == "cwd") {
                    std::filesystem::path path(text(field(action, "value")));
                    std::filesystem::create_directories(path);
                    std::filesystem::current_path(path);
                } else {
                    throw std::invalid_argument("Unknown admitted Context action");
                }
            } catch (const RuntimeLoggingError&) {
                ok = false;
            }
            auto step = detail::model_json(memory);
            detail::model_put(step, "op", op);
            detail::model_put(step, "ok", ok);
            steps.emplace_back(std::move(step));
        }
        auto result = detail::model_json(memory);
        detail::model_put(result, "steps", std::move(steps));
        std::cout << "TEAQL_PROBE_RESULT " << result.dump(memory) << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
