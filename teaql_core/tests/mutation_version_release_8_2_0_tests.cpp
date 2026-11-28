#include <teaql/core/mutation_version.hpp>
#include <array>
#include <limits>
#include <memory_resource>
#include <iostream>

int main() {
    using namespace teaql;
    auto resource = std::pmr::null_memory_resource();
    constexpr auto low = std::numeric_limits<std::int64_t>::min();
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    constexpr std::array versions{low,
                                  low + 1,
                                  low + 2,
                                  std::int64_t(-902),
                                  std::int64_t(-2),
                                  std::int64_t(-1),
                                  std::int64_t(0),
                                  std::int64_t(1),
                                  high - 1,
                                  high};
    for (auto version : versions) {
        auto update = mutation_version::updated(resource, version);
        auto deletion = mutation_version::deleted(resource, version);
        auto recovery = mutation_version::recovered(resource, version);
        if (bool(update) != (version > 0 && version < high) ||
            (update && update.value() != version + 1) || bool(deletion) != (version > 0) ||
            (deletion && deletion.value() != -version - 1) ||
            bool(recovery) != (version < 0 && version >= low + 2) ||
            (recovery && recovery.value() != -version + 1)) {
            std::cerr << "Version transition domain or boundary mismatch\n";
            return 1;
        }
    }
    auto error = mutation_version::recovered(resource, low);
    if (error || error.error().code != MutationVersionError::Code::Exhausted ||
        error.error().operation != MutationKind::Recover || error.error().version() != low) {
        return 1;
    }
    std::cout << "Checked allocation-free version transitions with NDEBUG\n";
    return 0;
}
