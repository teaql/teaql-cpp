#pragma once
#include <teaql/object_reference/codec.hpp>
#include <teaql/runtime/context.hpp>

namespace teaql::object_reference {
// Finish runtime configuration before opening its first UserContext.
class Configuration {
public:
    explicit Configuration(GlobalContext& global) : global_(global) {}

    Configuration& enable_default() {
        enabled_ = true;
        return *this;
    }

    template <class T, class... Args>
    Configuration& with_codec(Args&&... args) {
        global_.install_object_reference_codec<T>(std::forward<Args>(args)...);
        return *this;
    }

    Configuration& with_codec(ObjectReferenceCodec& existing) {
        global_.install_object_reference_codec(existing);
        return *this;
    }

    void install() {
        if (enabled_ && !global_.has_object_reference_codec()) {
            global_.install_object_reference_codec<AesGcmCodec>();
        }
    }

private:
    GlobalContext& global_;
    bool enabled_ = false;
};
}
