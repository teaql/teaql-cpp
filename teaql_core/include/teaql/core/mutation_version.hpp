#pragma once
#include <teaql/core/mutation.hpp>

namespace teaql {
struct MutationVersionError {
    enum class Code { InvalidUpdate, InvalidDelete, InvalidRecovery, Exhausted };
    Code code;
    MutationKind operation;
    std::int64_t original_version;

    std::int64_t version() const noexcept {
        return original_version;
    }

    String to_string(Memory) const;
    bool operator==(const MutationVersionError&) const = default;
};

namespace mutation_version {
using Transition = Result<std::int64_t, MutationVersionError>;
Transition updated(Memory, std::int64_t);
Transition deleted(Memory, std::int64_t);
Transition recovered(Memory, std::int64_t);
}
}
