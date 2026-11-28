#include <array>
#include <iostream>
#include <memory_resource>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
import teaql_runtime;

using namespace teaql;

class Collector final : public SampleDataLogSink {
public:
    using allocator_type = Allocator;

    Collector(std::allocator_arg_t, Allocator a) : records(a.resource()) {}

    Memory memory_resource() const noexcept override {
        return records.get_allocator().resource();
    }

    bool enabled(const UserContext&, const SampleDataLogMetadata& metadata) const override {
        return metadata.level == "INFO" && metadata.target == "imported_domain::sample_data";
    }

    void info(const UserContext&, std::string_view) const override {
        throw std::logic_error("Structured imported emission used the legacy callback");
    }

    void on_record(const UserContext& user_context,
                   const SampleDataLogRecord& record) const override {
        if (record.memory_resource() != user_context.memory_resource() ||
            record.location.line() == 0 || record.location.function_name()[0] == '\0' ||
            !std::string_view(record.location.file_name()).ends_with("generated_sample_data.hpp")) {
            throw std::logic_error("Imported record lost its actual Context or source");
        }
        records.emplace_back(record);
    }

    mutable Vector<SampleDataLogRecord> records;
};

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext global;
        auto user_context = global.make_user_context();
        auto& collector = global.make<Collector>();
        user_context->insert_resource(global, static_cast<SampleDataLogSink&>(collector));
        const std::array<GeneratedSampleStep, 0> steps{};
        auto& operation = [&]() -> SampleDataFuture& {
            String target("imported_domain::sample_data", user_context->memory_resource());
            auto& value = run_generated_sample_data(*user_context, {}, steps, target);
            target = "changed_before_poll";
            return value;
        }();
        if (!collector.records.empty() || !operation.wait() || collector.records.size() != 2) {
            throw std::logic_error("Imported source-aware sample sequence did not finish lazily");
        }
        user_context.reset();
        if (global.live_user_bytes() != 0 ||
            collector.records[0].memory_resource() != global.memory_resource() ||
            collector.records[0].target != "imported_domain::sample_data" ||
            collector.records[0].level != "INFO" ||
            !collector.records[0].message.starts_with("Starting sample data")) {
            throw std::logic_error("Imported explicit record copies did not survive User close");
        }
        std::cout << "Imported sample Info metadata, source and explicit retention passed\n";
    } catch (const std::exception& error) {
        std::pmr::set_default_resource(previous);
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::pmr::set_default_resource(previous);
}
