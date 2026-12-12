#pragma once
#include <teaql/memory/types.hpp>
#include <exception>
#include <cstdint>

namespace teaql {
class UserContext;

// Both directions preserve the application's concrete identity type.
class ObjectReferenceIdentity {
public:
    virtual ~ObjectReferenceIdentity() = default;
    virtual std::int64_t id() const = 0;
    virtual std::int64_t version() const = 0;
};

enum class ObjectReferenceFailure {
    Configuration,
    Unavailable,
    ProtectFailed,
    Invalid,
    RestoreFailed
};

class ObjectReferenceError final : public std::exception {
public:
    explicit ObjectReferenceError(ObjectReferenceFailure reason) : reason_(reason) {}

    const char* what() const noexcept override {
        switch (reason_) {
        case ObjectReferenceFailure::Configuration:
            return "REFERENCE_CONFIGURATION";
        case ObjectReferenceFailure::Unavailable:
            return "REFERENCE_UNAVAILABLE";
        case ObjectReferenceFailure::ProtectFailed:
            return "REFERENCE_PROTECT_FAILED";
        case ObjectReferenceFailure::Invalid:
            return "REFERENCE_INVALID";
        case ObjectReferenceFailure::RestoreFailed:
            return "REFERENCE_RESTORE_FAILED";
        }
        return "REFERENCE_UNAVAILABLE";
    }

private:
    ObjectReferenceFailure reason_;
};

class ObjectReferenceCodec {
public:
    virtual ~ObjectReferenceCodec() = default;
    virtual String
    protect(const UserContext&, std::string_view type, const ObjectReferenceIdentity&) const = 0;
    // The returned identity must remain live for the current Context.
    virtual const ObjectReferenceIdentity&
    restore(const UserContext&, std::string_view token, std::string_view expected_type) const = 0;
};
}
