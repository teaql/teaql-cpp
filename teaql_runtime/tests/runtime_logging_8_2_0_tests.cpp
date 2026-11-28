#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace teaql;
namespace fs = std::filesystem;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

std::string contents(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    check(bool(stream), "The retained file must be readable");
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

void file(const fs::path& path, std::string_view content) {
    std::ofstream stream(path, std::ios::binary);
    stream << content;
    stream.close();
    check(bool(stream), "The test fixture must be written successfully");
}

RuntimeLoggingOptions options(Memory memory,
                              const fs::path& directory,
                              std::string_view endpoint = "events.log",
                              std::string_view size = "50M",
                              std::string_view retention = "7") {
    RuntimeLoggingOptions result(std::allocator_arg, Allocator(memory));
    result.working_directory.emplace(directory.native(), memory);
    result.environment.emplace(memory);
    for (auto [key, value] : {std::pair{"TEAQL_LOG_ENDPOINT", endpoint},
                              {"TEAQL_LOG_MAX_SIZE", size},
                              {"TEAQL_LOG_MAX_FILES", retention}}) {
        result.environment->emplace(String(key, memory), String(value, memory));
    }
    return result;
}

unsigned records(Memory memory, const fs::path& path) {
    auto text = contents(path);
    std::string_view remaining = text;
    unsigned count = 0;
    while (!remaining.empty()) {
        auto newline = remaining.find('\n');
        check(newline != remaining.npos, "A complete record must end with LF");
        auto record = Json::parse(memory, remaining.substr(0, newline));
        check(record && std::holds_alternative<Json::Object>(record->data),
              "Every complete record is JSON");
        remaining.remove_prefix(newline + 1);
        ++count;
    }
    return count;
}

void lifetimes(const fs::path& directory) {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& source = user_context->make<RuntimeLoggingOptions>(
        options(user_context->memory_resource(), directory));
    source.log_name.emplace(160, 'n', user_context->memory_resource());
    source.model_names.emplace_back(200, 'm');
    source.environment->emplace(String(200, 'k', source.memory_resource()),
                                String(200, 'v', source.memory_resource()));
    auto& copy = global.make<RuntimeLoggingOptions>(source);
    check(copy.memory_resource() == global.memory_resource() &&
              copy.log_name->get_allocator().resource() == global.memory_resource() &&
              copy.model_names[0].get_allocator().resource() == global.memory_resource() &&
              copy.environment->begin()->first.get_allocator().resource() ==
                  global.memory_resource() &&
              copy.environment->begin()->second.get_allocator().resource() ==
                  global.memory_resource(),
          "Configuration and nested strings must deep-copy to the explicit owner");
    auto& logger = global.make_resource<RuntimeLogger>(source);
    auto local_options = options(user_context->memory_resource(), directory, "local.log");
    auto local = user_context->make_resource_ref<RuntimeLogger>(local_options);
    check(user_context->get(local).memory_resource() == user_context->memory_resource(),
          "A request-owned logger uses its UserContext");
    check(logger.memory_resource() == global.memory_resource() &&
              logger.log_name.get_allocator().resource() == global.memory_resource() &&
              logger.path->get_allocator().resource() == global.memory_resource(),
          "An application-owned logger cannot retain source configuration memory");
}

void closed_configuration(const fs::path& directory) {
    GlobalContext global;
    RuntimeLogger* logger;
    RuntimeLoggingOptions* retained_options;
    Ref<RuntimeLogger> local;
    {
        auto user_context = global.make_user_context();
        auto& configuration = user_context->make<RuntimeLoggingOptions>(
            options(user_context->memory_resource(), directory));
        configuration.log_name.emplace(160, 'n', user_context->memory_resource());
        configuration.model_names.emplace_back(200, 'm');
        configuration.environment->emplace(String("ignored", user_context->memory_resource()),
                                           String(512, 'e', user_context->memory_resource()));
        retained_options = &global.make<RuntimeLoggingOptions>(configuration);
        logger = &global.make_resource<RuntimeLogger>(configuration);
        auto& local_configuration = user_context->make<RuntimeLoggingOptions>(
            options(user_context->memory_resource(), directory, "local.log"));
        local = user_context->make_resource_ref<RuntimeLogger>(local_configuration);
    }
    auto next_user_context = global.make_user_context();
    auto scratch = next_user_context->memory_resource();
    const auto& retained_environment = *retained_options->environment;
    const auto& retained_value = retained_environment.find(std::string_view("ignored"))->second;
    check(retained_options->memory_resource() == global.memory_resource() &&
              retained_options->log_name->size() == 160 &&
              retained_options->log_name->get_allocator().resource() == global.memory_resource() &&
              retained_options->working_directory->get_allocator().resource() ==
                  global.memory_resource() &&
              retained_options->model_names.front().size() == 200 &&
              retained_options->model_names.front().get_allocator().resource() ==
                  global.memory_resource() &&
              retained_environment.get_allocator().resource() == global.memory_resource() &&
              retained_value.size() == 512 &&
              retained_value.get_allocator().resource() == global.memory_resource(),
          "An explicit destination copy owns all nested option strings after source close");
    check(logger->write(scratch, "INFO", "after.close", "Safe probe", Json(scratch)),
          "Global configuration remains valid after source Context closes");
    bool rejected = false;
    try {
        next_user_context->get(local);
    } catch (const std::exception&) {
        rejected = true;
    }
    check(rejected, "A checked reference cannot retain a closed User logger");
    check(records(scratch, directory / "events.log") == 2,
          "The independently owned logger appended exactly once");
}

void failures(const fs::path& directory) {
    GlobalContext global;
    auto memory = global.memory_resource();
    auto configuration = options(memory, directory, "events.log", "1", "0");
    auto& logger = global.make_resource<RuntimeLogger>(configuration);
    auto before = contents(directory / "events.log");
    fs::create_directory(directory / "events.log.1");
    check(!logger.write(memory, "INFO", "unwritten", "Safe probe", Json(memory)),
          "Foreign canonical archives must reject output");
    check(contents(directory / "events.log") == before &&
              fs::is_directory(directory / "events.log.1"),
          "Failed output must retain active and foreign destinations");
    fs::remove(directory / "events.log.1");
    file(directory / "events.log", "Foreign presentation\n");
    file(directory / "events.log.9", "Retained archive\n");
    check(!logger.write(memory, "INFO", "unwritten", "Safe probe", Json(memory)),
          "A presentation mismatch rejects a later write");
    check(contents(directory / "events.log") == "Foreign presentation\n" &&
              contents(directory / "events.log.9") == "Retained archive\n",
          "Presentation checks precede pruning and rotation");
    check(!fs::exists(directory / "events.log.lock"),
          "Failure must release the owned destination lock");
    check(!logger.write(memory, "DEBUG", "unwritten", "Safe probe", Json(memory)),
          "An unsupported level fails without changing the business result");
}

void byte_boundaries(const fs::path& directory) {
    GlobalContext global;
    auto memory = global.memory_resource();
    auto configuration = options(memory, directory, "calibration.log");
    auto& calibration = global.make_resource<RuntimeLogger>(configuration);
    auto startup = fs::file_size(directory / "calibration.log");
    auto fields = detail::model_json(memory);
    String unicode(memory);
    for (unsigned index = 0; index < 80; ++index) {
        unicode += "业务";
    }
    detail::model_put(fields, "text", unicode);
    check(calibration.write(memory, "INFO", "probe.event", "Safe probe", fields),
          "Calibration must succeed");
    auto maximum = fs::file_size(directory / "calibration.log");
    auto exact = options(memory, directory, "exact.log", std::to_string(maximum), "2");
    auto& logger = global.make_resource<RuntimeLogger>(exact);
    check(logger.write(memory, "INFO", "probe.event", "Safe probe", fields) &&
              fs::file_size(directory / "exact.log") == maximum &&
              !fs::exists(directory / "exact.log.1"),
          "An exact UTF-8 byte limit fits without premature rotation");
    check(logger.write(memory, "INFO", "probe.event", "Safe probe", fields) &&
              fs::file_size(directory / "exact.log.1") == maximum &&
              fs::file_size(directory / "exact.log") == maximum - startup,
          "Exceeding the byte limit rotates whole records");
    check(records(memory, directory / "exact.log.1") == 2 &&
              records(memory, directory / "exact.log") == 1,
          "Multibyte UTF-8 records must remain complete");
    auto tiny = options(memory, directory, "oversized.log", "1", "0");
    auto& oversized = global.make_resource<RuntimeLogger>(tiny);
    check(oversized.write(memory, "INFO", "probe.event", "Safe probe", fields) &&
              records(memory, directory / "oversized.log") == 1 &&
              !fs::exists(directory / "oversized.log.1"),
          "Zero retention preserves one oversized record without splitting");
}

void rollover(const fs::path& directory) {
    GlobalContext global;
    auto memory = global.memory_resource();
    auto configuration = options(memory, directory);
    auto& logger = global.make_resource<RuntimeLogger>(configuration);
    auto path = directory / "events.log";
    auto before = contents(path);
    auto old = std::chrono::system_clock::now() - std::chrono::hours(48);
    fs::last_write_time(path, fs::file_time_type::clock::from_sys(old));
    check(logger.write(memory, "INFO", "new.day", "Safe probe", Json(memory)) &&
              contents(directory / "events.log.1") == before && records(memory, path) == 1,
          "A changed UTC modification day rotates even below the size limit");
    auto& restarted = global.make_resource<RuntimeLogger>(configuration);
    check(records(memory, path) == 2 && restarted.path == logger.path,
          "A same-day restart appends to the canonical destination");
}

void canonical_destination(const fs::path& directory) {
    GlobalContext global;
    auto memory = global.memory_resource();
    auto configuration = options(memory, directory);
    auto& first = global.make_resource<RuntimeLogger>(configuration);
    fs::create_symlink(directory / "events.log", directory / "alias.log");
    auto other_configuration = options(memory, directory, "alias.log");
    auto& second = global.make_resource<RuntimeLogger>(other_configuration);
    check(first.path == second.path, "Existing aliases share canonical destination lock identity");
    check(first.write(memory, "INFO", "first", "Safe probe", Json(memory)) &&
              second.write(memory, "INFO", "second", "Safe probe", Json(memory)) &&
              records(memory, directory / "events.log") == 4,
          "Independent instances append without lost records");
}
}

int main(int argc, char** argv) {
    try {
        if (argc != 3) {
            throw std::invalid_argument("A contract and owned directory are required");
        }
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
        std::string_view contract = argv[1];
        fs::path directory = argv[2];
        if (contract == "lifetimes") {
            lifetimes(directory);
        } else if (contract == "closed_configuration") {
            closed_configuration(directory);
        } else if (contract == "failures") {
            failures(directory);
        } else if (contract == "byte_boundaries") {
            byte_boundaries(directory);
        } else if (contract == "rollover") {
            rollover(directory);
        } else if (contract == "canonical") {
            canonical_destination(directory);
        } else {
            throw std::invalid_argument("Unknown logger contract");
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
