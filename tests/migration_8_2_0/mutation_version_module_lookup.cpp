#include <cstdint>
#include <limits>
#include <memory_resource>
import teaql_core;

int main() {
    auto resource = std::pmr::null_memory_resource();
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    auto update = teaql::mutation_version::updated(resource, maximum - 1);
    auto deletion = teaql::mutation_version::deleted(resource, maximum);
    auto recovery = teaql::mutation_version::recovered(resource, minimum);
    return update && update.value() == maximum && deletion && deletion.value() == minimum &&
                   !recovery &&
                   recovery.error().code == teaql::MutationVersionError::Code::Exhausted &&
                   recovery.error().operation == teaql::MutationKind::Recover
               ? 0
               : 1;
}
