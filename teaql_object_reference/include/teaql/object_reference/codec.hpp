#pragma once
#include <teaql/runtime/object_reference.hpp>
#include <array>

namespace teaql::object_reference {
class Identity final : public ObjectReferenceIdentity {
public:
    Identity(std::int64_t id, std::int64_t version) : id_(id), version_(version) {}

    std::int64_t id() const override {
        return id_;
    }

    std::int64_t version() const override {
        return version_;
    }

private:
    std::int64_t id_;
    std::int64_t version_;
};

// Construction reads and validates the canonical environment key exactly once.
class AesGcmCodec final : public ObjectReferenceCodec {
public:
    AesGcmCodec();
    ~AesGcmCodec() override;
    AesGcmCodec(const AesGcmCodec&) = delete;
    AesGcmCodec& operator=(const AesGcmCodec&) = delete;
    String
    protect(const UserContext&, std::string_view, const ObjectReferenceIdentity&) const override;
    const ObjectReferenceIdentity&
    restore(const UserContext&, std::string_view, std::string_view) const override;

private:
    std::array<unsigned char, 32> key_{};
};
}
