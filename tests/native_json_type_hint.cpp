// Current regression, separate from sealed historical qualification drivers.
#include <teaql/runtime/context.hpp>
#include <teaql/runtime/detail/json_hydration.hpp>
#include <array>
#include <iostream>
#include <stdexcept>
#include <string_view>

void check(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
    std::cout << "PASS " << message << '\n';
}

int main() {
    try {
        teaql::GlobalContext global;
        auto owner = global.make_user_context();
        auto memory = owner->memory_resource();
        teaql::EntityDescriptor descriptor(
            std::allocator_arg, teaql::Allocator(memory), "NativeView");
        teaql::detail::JsonReadSession session(*owner);
        const std::array identities{
            &teaql::RuntimeSubtypeIdentity::literal<"NativeView", "NativeView">(),
            &teaql::RuntimeSubtypeIdentity::literal<"NativeView", "NativeChild">()};
        for (auto name : {"NativeView", "NativeChild"}) {
            teaql::Json::Object object(memory);
            object.emplace(teaql::String("_type_", memory), teaql::Json(memory, name));
            object.emplace(teaql::String("_extension", memory), teaql::Json(memory, "opaque"));
            teaql::Json input(memory, object);
            std::optional<teaql::EntityRuntimeState> state;
            auto row = session.decode(descriptor, input, true, state);
            check(bool(row), "readonly hint object parses");
            auto* hint = row.value().get("_type_");
            check(hint && hint->try_text() && *hint->try_text() == name,
                  "reserved runtime type is native text rather than opaque JSON");
            auto* extension = row.value().get("_extension");
            check(extension && std::holds_alternative<teaql::Json>(extension->data),
                  "ordinary readonly dynamic property keeps its JSON carrier");
            auto decoded =
                teaql::decode_runtime_subtype(memory, row.value(), "NativeView", identities);
            check(decoded && decoded.value() && decoded.value()->for_view("NativeView") == name,
                  "same view and declared direct child are admitted");
            auto denied = session.decode(descriptor, input, false, state);
            check(!denied, "readonly dynamic capability gate remains enforced");
        }
        for (auto payload : {R"({})", R"({"_type_":null})"}) {
            auto input = teaql::Json::parse(memory, payload);
            check(bool(input), "empty or NULL hint fixture parses");
            std::optional<teaql::EntityRuntimeState> state;
            auto row = session.decode(descriptor, *input, true, state);
            check(bool(row), "empty or NULL hint object parses");
            auto decoded =
                teaql::decode_runtime_subtype(memory, row.value(), "NativeView", identities);
            check(decoded && !decoded.value(), "missing and NULL retain no runtime hint");
        }
        for (auto payload :
             {R"({"_type_":"UnknownChild"})", R"({"_type_":true})", R"({"_type_":7})"}) {
            auto input = teaql::Json::parse(memory, payload);
            check(bool(input), "invalid hint fixture parses");
            std::optional<teaql::EntityRuntimeState> state;
            auto row = session.decode(descriptor, *input, true, state);
            check(bool(row), "scalar parser preserves value for native type validation");
            auto decoded =
                teaql::decode_runtime_subtype(memory, row.value(), "NativeView", identities);
            check(!decoded, "unknown and non-text hints remain rejected");
        }
        auto forbidden = teaql::Json::parse(memory, R"({"_type_":"NativeChild","_is_new":true})");
        check(bool(forbidden), "forbidden-state fixture parses");
        std::optional<teaql::EntityRuntimeState> state;
        check(!session.decode(descriptor, *forbidden, true, state),
              "incoming mutation/runtime state remains forbidden");
        std::cout << "NATIVE_JSON_TYPE_HINT_OK\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "NATIVE_JSON_TYPE_HINT_FAILED " << error.what() << '\n';
        return 1;
    }
}
