#include <teaql/runtime/context.hpp>
#include <teaql/runtime/log_manager.hpp>
#include <teaql/runtime/runtime_logging.hpp>
#include <teaql/runtime/detail/audit_privacy.hpp>
#include <teaql/core/detail/debug.hpp>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <unistd.h>

using namespace teaql;
namespace fs = std::filesystem;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <class Function>
void rejected(Function&& function, const char* message) {
    bool failed = false;
    try {
        function();
    } catch (const std::logic_error&) {
        failed = true;
    }
    check(failed, message);
}

RawAuditEvent event(Memory memory) {
    Record values(memory);
    values.emplace("id", Value(memory, std::uint64_t(7)));
    values.emplace("name", Value(memory, "PRIVATE-LIFECYCLE-BUSINESS"));
    return RawAuditEvent::created(memory, "Order", values);
}

SqlLogEntry sql(Memory memory) {
    SqlLogEntry entry(std::allocator_arg, Allocator(memory), SqlLogOperation::Select);
    entry.sql = "SELECT 1";
    entry.log_context.database_kind.emplace("sqlite", memory);
    entry.log_context.generated_sql = true;
    entry.log_context.execution_outcome = SqlExecutionOutcome::Success;
    return entry;
}

std::size_t occurrences(std::string_view text, std::string_view needle) {
    std::size_t count = 0;
    for (std::size_t position = 0; (position = text.find(needle, position)) != text.npos;
         position += needle.size()) {
        ++count;
    }
    return count;
}

class Capture {
public:
    explicit Capture(std::FILE* stream, const char* path = nullptr)
        : stream_(stream), saved_(::dup(::fileno(stream))),
          target_(path ? std::fopen(path, "wb+") : std::tmpfile()) {
        if (saved_ < 0 || !target_) {
            throw std::runtime_error("Cannot create the owned stream capture");
        }
        std::fflush(stream_);
        check(::dup2(::fileno(target_), ::fileno(stream_)) >= 0, "Cannot redirect the stream");
        std::clearerr(stream_);
    }

    ~Capture() {
        std::fflush(stream_);
        ::dup2(saved_, ::fileno(stream_));
        ::close(saved_);
        std::clearerr(stream_);
        std::fclose(target_);
    }

    std::string read() {
        std::fflush(stream_);
        std::rewind(target_);
        std::string output;
        char buffer[1024];
        for (;;) {
            auto count = std::fread(buffer, 1, sizeof(buffer), target_);
            output.append(buffer, count);
            if (count < sizeof(buffer)) {
                return output;
            }
        }
    }

private:
    std::FILE* stream_;
    int saved_;
    std::FILE* target_;
};

std::size_t records(const fs::path& root, std::string_view wanted) {
    std::ifstream input(root / "runtime.log");
    check(input.good(), "The actual runtime log must exist");
    std::size_t count = 0;
    std::string line;
    while (std::getline(input, line)) {
        Arena scratch(4096, std::pmr::new_delete_resource());
        auto value = Json::parse(&scratch, line);
        check(value.has_value(), "Each actual record must be JSON");
        const auto& fields = std::get<Json::Object>(value->data);
        auto position = fields.find("event");
        check(position != fields.end(), "Every actual record needs its event");
        count += std::get<String>(position->second.data) == wanted;
    }
    return count;
}

void warning_domains() {
    setenv("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS",
           "I_UNDERSTAND_SENSITIVE_DATA_MAY_BE_WRITTEN_TO_DISK",
           1);
    Capture errors(stderr);
    {
        GlobalContext global;
        auto user_context = global.make_user_context();
        auto next_user_context = global.make_user_context();
        auto memory = user_context->memory_resource();
        Vector<String> masks(memory);
        masks.emplace_back("name");
        (void)build_safe_audit_field(memory, "password", "SECRET", {}, {});
        (void)build_safe_audit_field(memory, "name", {}, masks, {});
        check(errors.read().empty(), "Credential and absent fields do not trigger the warning");
        (void)build_safe_audit_field(memory, "name", "business", masks, {});
        check(detail::audit_plaintext_enabled(next_user_context->memory_resource()),
              "The second Context shares its application's acknowledgement");
        check(occurrences(errors.read(), "TeaQL WARNING:") == 1,
              "One application warning is shared across entry points");
        unsetenv("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS");
        check(!global.log_manager().plaintext_enabled(), "The acknowledgement is not cached");
        setenv("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS",
               "I_UNDERSTAND_SENSITIVE_DATA_MAY_BE_WRITTEN_TO_DISK",
               1);
        check(global.log_manager().plaintext_enabled(), "Acknowledgement can be re-enabled");
        check(occurrences(errors.read(), "TeaQL WARNING:") == 1,
              "Re-enabling acknowledgement does not repeat the warning");
    }
    {
        GlobalContext independent;
        check(independent.log_manager().plaintext_enabled(), "Independent acknowledgement is read");
    }
    check(occurrences(errors.read(), "TeaQL WARNING:") == 2,
          "Independent applications do not share warning state");
}

void domains(const fs::path& root) {
    GlobalContext global;
    GlobalContext other;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& manager = global.log_manager();
    check(&manager == &global.log_manager(), "One LogManager belongs to the application");
    rejected(
        [&] {
            user_context->make<LogManager>(global);
        },
        "LogManager cannot be User-owned");
    rejected(
        [&] {
            global.make<LogManager>(other);
        },
        "LogManager cannot borrow another application");
    {
        auto input = event(memory);
        auto before = detail::debug_audit_event(memory, input);
        manager.write_audit_log(memory, input);
        check(detail::debug_audit_event(memory, input) == before,
              "Output cannot mutate its source");
        rejected(
            [&] {
                other.log_manager().write_audit_log(memory, input);
            },
            "Foreign scratch is rejected before output");
    }
    user_context.reset();
    const auto before = global.allocation_stats();
    for (unsigned index = 0; index < 32; ++index) {
        auto next_user_context = global.make_user_context();
        auto scratch = next_user_context->memory_resource();
        {
            auto input = event(scratch);
            input.values.emplace("large", Value(scratch, String(65536, 'x', scratch)));
            manager.write_audit_log(scratch, input);
        }
        next_user_context->close();
        check(next_user_context->allocation_stats().live_blocks == 0,
              "Every request returns all blocks after synchronous logging");
    }
    const auto after = global.allocation_stats();
    check(after.live_bytes == before.live_bytes && after.total_blocks == before.total_blocks,
          "Default-cache hits retain no per-request payload or lookup data globally");
    check(records(root, "runtime.start") == 1 && records(root, "audit.event") == 33,
          "Actual output reuses startup and retains every requested audit record");
}

class TrackingMemory final : public std::pmr::memory_resource {
public:
    std::size_t live_bytes = 0;

private:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        auto* result = std::pmr::new_delete_resource()->allocate(bytes, alignment);
        live_bytes += bytes;
        return result;
    }

    void do_deallocate(void* pointer, std::size_t bytes, std::size_t alignment) override {
        if (bytes > live_bytes) {
            std::terminate();
        }
        std::pmr::new_delete_resource()->deallocate(pointer, bytes, alignment);
        live_bytes -= bytes;
    }

    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

struct NativeSentinel {
    bool* destroyed;

    explicit NativeSentinel(bool* value) : destroyed(value) {}

    ~NativeSentinel() {
        *destroyed = true;
    }
};

struct ClosingEvidence {
    GlobalContext* global = nullptr;
    Memory memory = nullptr;
    bool* native_destroyed = nullptr;
    bool done = false;
    bool public_identity_preserved = false;
    std::string error;
};

void finish_log(void* raw) noexcept {
    auto& evidence = *static_cast<ClosingEvidence*>(raw);
    try {
        auto& arena = detail::resource_arena(evidence.memory);
        check(arena.closing() && !arena.closed() && !*evidence.native_destroyed,
              "Final logging precedes native cleanup and reclamation");
        const auto identities = arena.stats().issued_objects;
        auto input = event(evidence.memory);
        evidence.global->log_manager().write_audit_log(evidence.memory, input);
        evidence.public_identity_preserved = identities == arena.stats().issued_objects;
        evidence.done = true;
    } catch (const std::exception& error) {
        evidence.error = error.what();
    } catch (...) {
        evidence.error = "Unknown final logging failure";
    }
}

void quiescence(const fs::path& root, bool cold_global) {
    TrackingMemory upstream;
    bool user_destroyed = false;
    bool global_destroyed = false;
    ClosingEvidence global_evidence;
    Arena::Quiescence global_stop;
    {
        GlobalContext global(&upstream);
        global.make_resource<NativeSentinel>(&global_destroyed);
        if (!cold_global) {
            auto user_context = global.make_user_context();
            user_context->make_resource<NativeSentinel>(&user_destroyed);
            ClosingEvidence child{&global, user_context->memory_resource(), &user_destroyed};
            Arena::Quiescence stop;
            stop.attach(detail::resource_arena(child.memory), &child, finish_log);
            user_context->close();
            check(child.done && child.public_identity_preserved,
                  "User quiescence must finish logging without new public identities");
            check(user_destroyed && user_context->allocation_stats().live_blocks == 0,
                  "User native resources and all blocks are reclaimed afterwards");
        }
        (void)global.log_manager();
        global_evidence.global = &global;
        global_evidence.memory = global.memory_resource();
        global_evidence.native_destroyed = &global_destroyed;
        global_stop.attach(
            detail::resource_arena(global.memory_resource()), &global_evidence, finish_log);
    }
    if (!global_evidence.done) {
        throw std::runtime_error("Global final logging failed: " + global_evidence.error);
    }
    check(global_evidence.public_identity_preserved && global_destroyed && upstream.live_bytes == 0,
          "Final diagnostics publish no identities; cleanup returns every upstream byte");
    check(records(root, "runtime.start") == 1 &&
              records(root, "audit.event") == (cold_global ? 1 : 2),
          "Actual final records survive complete application destruction");
}

void scope_rejection(const fs::path& root) {
    GlobalContext global;
    GlobalContext foreign;
    auto user_context = global.make_user_context();
    auto foreign_user_context = foreign.make_user_context();
    auto memory = user_context->memory_resource();
    user_context->close();
    setenv("TEAQL_LOG_ENDPOINT", "off", 1);
    setenv("TEAQL_AUDIT_LOG", "_silent", 1);
    setenv("TEAQL_SQL_LOG", "_silent", 1);
    auto& manager = global.log_manager();
    auto input = event(global.memory_resource());
    auto entry = sql(global.memory_resource());
    const auto length = fs::file_size(root / "runtime.log");
    rejected(
        [&] {
            manager.write_audit_log(memory, input);
        },
        "Closed scratch precedes audit filtering");
    rejected(
        [&] {
            manager.write_sql_log(memory, {}, entry);
        },
        "Closed scratch precedes the off gate");
    rejected(
        [&] {
            manager.write_sensitive_audit_log(memory, input);
        },
        "Closed scratch precedes acknowledgement");
    rejected(
        [&] {
            manager.write_sensitive_sql_log(memory, {}, entry);
        },
        "Closed SQL scratch is rejected");
    rejected(
        [&] {
            manager.write_audit_log(foreign_user_context->memory_resource(), input);
        },
        "Foreign scratch precedes disabled output");
    Arena generic(4096, std::pmr::new_delete_resource());
    rejected(
        [&] {
            manager.write_audit_log(&generic, input);
        },
        "Generic scratch cannot supply application identity");
    check(fs::file_size(root / "runtime.log") == length, "Rejected scopes perform no output");
}

void threads(const fs::path& root) {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto& manager = global.log_manager();
    auto input = event(memory);
    auto entry = sql(memory);
    setenv("TEAQL_LOG_ENDPOINT", "off", 1);
    setenv("TEAQL_AUDIT_LOG", "_silent", 1);
    setenv("TEAQL_SQL_LOG", "_silent", 1);
    unsigned failures = 0;
    auto attempt = [&](auto&& call) {
        try {
            call();
        } catch (const std::logic_error&) {
            ++failures;
        }
    };
    std::thread worker([&] {
        attempt([&] {
            (void)manager.config();
        });
        attempt([&] {
            (void)manager.plaintext_enabled();
        });
        attempt([&] {
            manager.write_audit_log(memory, input);
        });
        attempt([&] {
            manager.write_sql_log(memory, {}, entry);
        });
        attempt([&] {
            manager.write_sensitive_audit_log(memory, input);
        });
        attempt([&] {
            manager.write_sensitive_sql_log(memory, {}, entry);
        });
    });
    worker.join();
    check(failures == 6, "Every LogManager entry rejects foreign threads before silent/off paths");
    check(records(root, "runtime.start") == 1 && records(root, "audit.event") == 0,
          "Rejected worker calls perform no output");
}

void dead_resource(const fs::path& root) {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& logger = user_context->runtime_logger();
    auto& arena = detail::resource_arena(global.memory_resource());
    auto slot = arena.slot_for_address(&logger);
    check(slot != 0, "The ordinary default logger is a registered native resource");
    arena.destroy(slot, typeid(RuntimeLogger), arena.allocation_identity(slot));
    bool dead = false;
    try {
        (void)user_context->runtime_logger();
    } catch (const ReferenceError& error) {
        dead = error.kind() == ReferenceError::Kind::Dead;
    }
    check(dead, "An explicitly destroyed native resource invalidates checked access");
    bool failed = false;
    auto input = event(user_context->memory_resource());
    try {
        global.log_manager().write_audit_log(user_context->memory_resource(), input);
    } catch (const RuntimeLoggingError&) {
        failed = true;
    }
    check(failed && records(root, "audit.event") == 0,
          "A stale cached native resource cannot be dereferenced or produce output");
}

void file_failure(const fs::path& root) {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto input = event(user_context->memory_resource());
    fs::remove(root / "runtime.log");
    fs::create_directory(root / "runtime.log");
    global.log_manager().write_audit_log(user_context->memory_resource(), input);
    global.log_manager().write_audit_log(user_context->memory_resource(), input);
    check(fs::is_directory(root / "runtime.log"),
          "Failed writes preserve the controlled destination");
}

void warning_failure() {
    setenv("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS",
           "I_UNDERSTAND_SENSITIVE_DATA_MAY_BE_WRITTEN_TO_DISK",
           1);
    GlobalContext global;
    auto& manager = global.log_manager();
    {
        Capture full(stderr, "/dev/full");
        bool failed = false;
        try {
            (void)manager.plaintext_enabled();
        } catch (const std::runtime_error&) {
            failed = true;
        }
        check(failed, "The acknowledgement warning surfaces its stream failure");
    }
    bool poisoned = false;
    try {
        (void)manager.plaintext_enabled();
    } catch (const std::runtime_error&) {
        poisoned = true;
    }
    check(poisoned, "A failed acknowledgement warning preserves its once state");
}

#if defined(__GLIBC__)
struct CloseCookie {
    Arena* arena;
};

ssize_t close_from_write(void* raw, const char*, std::size_t size) {
    if (size == 0) {
        return 0;
    }
    static_cast<CloseCookie*>(raw)->arena->close();
    // Never resume a log operation after an unfixed reclamation. This gives the
    // regression an exact result without deliberately accessing freed memory.
    constexpr char returned[] = "TEAQL_LOG_CLOSE_RETURNED\n";
    (void)::write(STDERR_FILENO, returned, sizeof(returned) - 1);
    std::_Exit(87);
}

class CookieOutput {
public:
    CookieOutput(std::FILE*& stream, CloseCookie& state) : stream_(stream), saved_(stream) {
        cookie_io_functions_t functions{};
        functions.write = close_from_write;
        cookie_ = ::fopencookie(&state, "w", functions);
        check(cookie_ != nullptr, "Cannot create the controlled native writer");
        check(std::setvbuf(cookie_, nullptr, _IONBF, 0) == 0, "Cannot disable writer buffering");
        stream_ = cookie_;
    }

    ~CookieOutput() {
        stream_ = saved_;
        std::fclose(cookie_);
    }

private:
    std::FILE*& stream_;
    std::FILE* saved_;
    std::FILE* cookie_ = nullptr;
};
#endif

void reentrant(std::string_view mode) {
#if defined(__GLIBC__)
    check(mode == "reentrant_warning" || mode == "reentrant_field" || mode == "reentrant_global" ||
              mode == "reentrant_audit" || mode == "reentrant_sql" ||
              mode == "reentrant_sensitive_audit" || mode == "reentrant_sensitive_sql",
          "An exact controlled-writer contract is required");
    std::set_terminate([] {
        constexpr char rejected[] = "TEAQL_LOG_CLOSE_REJECTED\n";
        (void)::write(STDERR_FILENO, rejected, sizeof(rejected) - 1);
        std::_Exit(86);
    });
    GlobalContext global;
    auto& manager = global.log_manager();
    if (mode == "reentrant_warning") {
        setenv("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS",
               "I_UNDERSTAND_SENSITIVE_DATA_MAY_BE_WRITTEN_TO_DISK",
               1);
        CloseCookie state{&detail::resource_arena(global.memory_resource())};
        CookieOutput output(stderr, state);
        (void)manager.plaintext_enabled();
    } else if (mode == "reentrant_field") {
        setenv("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS",
               "I_UNDERSTAND_SENSITIVE_DATA_MAY_BE_WRITTEN_TO_DISK",
               1);
        auto user_context = global.make_user_context();
        auto memory = user_context->memory_resource();
        Vector<String> masks(memory);
        masks.emplace_back("name");
        CloseCookie state{&detail::resource_arena(memory)};
        CookieOutput output(stderr, state);
        (void)build_safe_audit_field(memory, "name", "PRIVATE-LIFECYCLE-BUSINESS", masks, {});
    } else if (mode == "reentrant_global") {
        setenv("TEAQL_LOG_ENDPOINT", "stdout", 1);
        auto input = event(global.memory_resource());
        manager.write_audit_log(global.memory_resource(), input);
        CloseCookie state{&detail::resource_arena(global.memory_resource())};
        CookieOutput output(stdout, state);
        manager.write_audit_log(global.memory_resource(), input);
    } else {
        setenv("TEAQL_LOG_ENDPOINT", "stdout", 1);
        auto user_context = global.make_user_context();
        auto memory = user_context->memory_resource();
        auto input = event(memory);
        auto entry = sql(memory);
        if (mode == "reentrant_sensitive_audit" || mode == "reentrant_sensitive_sql") {
            setenv("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS",
                   "I_UNDERSTAND_SENSITIVE_DATA_MAY_BE_WRITTEN_TO_DISK",
                   1);
            setenv("TEAQL_AUDIT_LOG", "_full_with_payload", 1);
            setenv("TEAQL_AUDIT_DEBUG_ENDPOINT", "stdout", 1);
            setenv("TEAQL_SQL_DEBUG_ENDPOINT", "stdout", 1);
            (void)manager.plaintext_enabled();
        }
        CloseCookie state{&detail::resource_arena(memory)};
        CookieOutput output(stdout, state);
        if (mode == "reentrant_sql") {
            manager.write_sql_log(memory, {}, entry);
        } else if (mode == "reentrant_sensitive_sql") {
            manager.write_sensitive_sql_log(memory, {}, entry);
        } else if (mode == "reentrant_sensitive_audit") {
            manager.write_sensitive_audit_log(memory, input);
        } else {
            manager.write_audit_log(memory, input);
        }
    }
    throw std::runtime_error("The controlled native writer did not request closure");
#else
    (void)mode;
    throw std::runtime_error("The controlled stdio fixture requires native glibc");
#endif
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 3, "A lifecycle contract and owned root are required");
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
        const std::string_view mode(argv[1]);
        const fs::path root(argv[2]);
        check(fs::current_path() == root, "The owned lifecycle root must be the working directory");
        if (mode == "warning") {
            warning_domains();
        } else if (mode == "domains") {
            domains(root);
        } else if (mode == "quiescence" || mode == "global_cold") {
            quiescence(root, mode == "global_cold");
        } else if (mode == "scope_rejection") {
            scope_rejection(root);
        } else if (mode == "threads") {
            threads(root);
        } else if (mode == "dead_resource") {
            dead_resource(root);
        } else if (mode == "file_failure") {
            file_failure(root);
        } else if (mode == "warning_failure") {
            warning_failure();
        } else if (mode.starts_with("reentrant_")) {
            reentrant(mode);
        } else {
            throw std::invalid_argument("Unknown admitted LogManager lifecycle contract");
        }
        std::cout << "TEAQL_LOG_MANAGER_LIFECYCLE_OK " << mode << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
