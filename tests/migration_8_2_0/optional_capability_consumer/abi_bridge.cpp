#include <teaql/core/object_storage.hpp>
#include <teaql/runtime/http.hpp>
#include <typeinfo>

const std::type_info& installed_key_type() {
    return typeid(teaql::ObjectKey);
}

const std::type_info& installed_http_type() {
    return typeid(teaql::HttpCall);
}

auto installed_key_factory()
    -> teaql::Result<teaql::ObjectKey, teaql::StorageError> (*)(teaql::Memory, std::string_view) {
    return &teaql::ObjectKey::create;
}

auto installed_response_factory()
    -> teaql::Result<teaql::HttpResponse, teaql::HttpFailure> (*)(teaql::Memory,
                                                                  std::uint16_t,
                                                                  std::span<const std::uint8_t>,
                                                                  std::uint8_t) {
    return &teaql::HttpResponse::create;
}
