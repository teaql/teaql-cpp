#include <teaql/core/mutation_version.hpp>
#include <charconv>
#include <limits>

namespace teaql {
String MutationVersionError::to_string(Memory resource) const {
    String message(resource);
    switch (code) {
    case Code::InvalidUpdate:
        message = "update requires a positive original version, got ";
        break;
    case Code::InvalidDelete:
        message = "soft deletion requires a positive original version, got ";
        break;
    case Code::InvalidRecovery:
        message = "recovery requires a negative original version, got ";
        break;
    case Code::Exhausted: {
        constexpr std::string_view names[]{"Insert", "Update", "Delete", "Recover"};
        if (static_cast<unsigned>(operation) >= std::size(names)) {
            throw std::invalid_argument("Unknown mutation kind");
        }
        message = names[static_cast<unsigned>(operation)];
        message += " cannot advance exhausted version ";
        break;
    }
    default:
        throw std::invalid_argument("Unknown mutation version error");
    }
    char digits[32];
    auto converted = std::to_chars(digits, digits + sizeof(digits), original_version);
    message.append(digits, converted.ptr);
    if (code == Code::InvalidDelete) {
        message += "; use explicit recovery for a tombstone";
        return message;
    }
    if (code == Code::Exhausted) {
        message += " within signed 64-bit range";
    }
    return message;
}

namespace mutation_version {
namespace {
Transition invalid(Memory resource,
                   MutationVersionError::Code code,
                   MutationKind operation,
                   std::int64_t version) {
    return Transition::err(resource, MutationVersionError{code, operation, version});
}
}

Transition updated(Memory resource, std::int64_t version) {
    if (version <= 0) {
        return invalid(
            resource, MutationVersionError::Code::InvalidUpdate, MutationKind::Update, version);
    }
    if (version == std::numeric_limits<std::int64_t>::max()) {
        return invalid(
            resource, MutationVersionError::Code::Exhausted, MutationKind::Update, version);
    }
    return Transition::ok(resource, version + 1);
}

Transition deleted(Memory resource, std::int64_t version) {
    if (version <= 0) {
        return invalid(
            resource, MutationVersionError::Code::InvalidDelete, MutationKind::Delete, version);
    }
    // Negate first: MAX has a valid tombstone at MIN.
    return Transition::ok(resource, -version - 1);
}

Transition recovered(Memory resource, std::int64_t version) {
    if (version >= 0) {
        return invalid(
            resource, MutationVersionError::Code::InvalidRecovery, MutationKind::Recover, version);
    }
    if (version <= std::numeric_limits<std::int64_t>::min() + 1) {
        return invalid(
            resource, MutationVersionError::Code::Exhausted, MutationKind::Recover, version);
    }
    return Transition::ok(resource, -version + 1);
}
}
}
