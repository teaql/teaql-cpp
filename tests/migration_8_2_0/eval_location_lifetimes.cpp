#include <teaql/core/eval_location.hpp>
#include <teaql/memory/arena.hpp>
#include <iostream>

using namespace teaql;

namespace {
void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

class FailingResource final : public std::pmr::memory_resource {
public:
    std::optional<std::size_t> remaining;
    std::size_t allocations = 0;
    std::size_t live_bytes = 0;

private:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (remaining) {
            if (*remaining == 0) {
                throw std::bad_alloc();
            }
            --*remaining;
        }
        auto* out = std::pmr::new_delete_resource()->allocate(bytes, alignment);
        live_bytes += bytes;
        ++allocations;
        return out;
    }

    void do_deallocate(void* pointer, std::size_t bytes, std::size_t alignment) override {
        live_bytes -= bytes;
        std::pmr::new_delete_resource()->deallocate(pointer, bytes, alignment);
    }

    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    Arena source(128, std::pmr::new_delete_resource());
    Arena destination(128, std::pmr::new_delete_resource());
    auto& path = source.make<ExpressionPath>(
        ExpressionPath::root(&source, "E::node(<root>)")
            .member_as("a_long_missing_relationship_name", "longRelationship"));
    path.mark_missing();
    auto& leaf = source.make<ExpressionPath>(path.first().member("a_long_unavailable_field_name"));
    auto& diagnostic = source.make<NotLoadedDiagnostic>(
        NotLoadedDiagnostic::from_path(&source, leaf, "fallback", "orIfNull(<fallback>)"));
    diagnostic.with_profile(JsonFieldNamingProfile::PascalCase);
    auto& copy = destination.make<NotLoadedDiagnostic>(diagnostic);
    auto& copied_path = destination.make<ExpressionPath>(leaf);
    auto& wire = source.make<WireNotLoadedDiagnostic>(diagnostic.to_wire(&source));
    auto& copied_wire = destination.make<WireNotLoadedDiagnostic>(wire);
    auto& copied_guidance = destination.make<PreloadGuidance>(wire.suggested_fix);
    auto& moved = destination.make<NotLoadedDiagnostic>(diagnostic);
    moved = std::move(diagnostic);
    check(moved.memory_resource() == &destination && diagnostic.memory_resource() == &source,
          "Cross-domain move assignment must copy into the destination domain");
    auto expected_wire = copied_wire.to_json(&destination).dump(&destination);
    auto expected_human = copy.to_string(&destination);
    FailingResource failing;
    auto root = ObjectLocation::root(&destination);
    std::size_t copy_allocations = 0;
    {
        NotLoadedDiagnostic target(std::allocator_arg, Allocator(&failing), root, "before");
        auto before = failing.allocations;
        target = std::move(diagnostic);
        copy_allocations = failing.allocations - before;
    }
    check(copy_allocations > 1 && failing.live_bytes == 0,
          "The long diagnostic exercises nested allocation and cleanup");
    for (std::size_t budget = 0; budget < copy_allocations; ++budget) {
        NotLoadedDiagnostic target(std::allocator_arg, Allocator(&failing), root, "before");
        auto before = target.to_string(&destination);
        failing.remaining = budget;
        bool rejected = false;
        try {
            target = std::move(diagnostic);
        } catch (const std::bad_alloc&) {
            rejected = true;
        }
        failing.remaining.reset();
        check(rejected && target.to_string(&destination) == before,
              "A failed destination copy must retain the original target");
        check(diagnostic.to_string(&destination) == expected_human,
              "Failed or cross-domain moves must retain the source");
    }
    check(failing.live_bytes == 0, "Every partial destination allocation must be released");
    source.close();
    check(source.stats().live_bytes == 0, "Source close returns every arena block");
    check(copy.to_string(&destination) == expected_human &&
              moved.to_string(&destination) == expected_human,
          "Retained diagnostics must survive actual source destruction");
    check(copy.to_wire(&destination).to_json(&destination).dump(&destination) == expected_wire &&
              copied_wire.to_json(&destination).dump(&destination) == expected_wire,
          "Nested vectors, optional strings and naming configuration belong to the destination");
    check(copied_guidance.to_json(&destination).dump(&destination) ==
              copied_wire.suggested_fix.to_json(&destination).dump(&destination),
          "Preload guidance retains its explicit destination");
    check(
        copied_path.render(&destination, true) ==
            "E::node(<root>).longRelationship()<broken>.first().get_a_long_unavailable_field_name()",
        "Path storage is copied while program-lifetime metadata remains explicit");
    std::cout << "Core E diagnostics retain explicit domains and survive allocation failure\n";
}
