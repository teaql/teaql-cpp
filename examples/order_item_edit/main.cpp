#include "order_item.hpp"
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <charconv>
#include <cstdlib>
#include <iostream>

namespace {
using namespace teaql;
using order_item_edit::OrderItem;
namespace ref = object_reference;

std::int32_t requested_quantity(int argc, char** argv) {
    if (argc == 1) {
        return 5;
    }
    if (argc == 2) {
        std::string_view input(argv[1]);
        std::int32_t value{};
        auto [end, error] = std::from_chars(input.data(), input.data() + input.size(), value);
        if (error == std::errc{} && end == input.data() + input.size() && value > 0) {
            return value;
        }
    }
    throw std::invalid_argument("Usage: order_item_edit [positive quantity up to 2147483647]");
}

void configure_demo_key() {
    constexpr auto name = "TEAQL_SECURE_DOC_REF_KEY";
    if (std::getenv(name)) {
        return;
    }
    std::array<unsigned char, 32> key{};
    std::array<unsigned char, 45> encoded{};
    if (RAND_bytes(key.data(), key.size()) != 1 ||
        EVP_EncodeBlock(encoded.data(), key.data(), key.size()) != 44) {
        throw std::runtime_error("Could not generate a demo key");
    }
#ifdef _WIN32
    auto status = _putenv_s(name, reinterpret_cast<const char*>(encoded.data()));
#else
    auto status = setenv(name, reinterpret_cast<const char*>(encoded.data()), 0);
#endif
    if (status != 0) {
        throw std::runtime_error("Could not configure the demo key");
    }
}

template <class T>
T result(Result<T, entity_json::Error> value) {
    if (!value) {
        throw std::runtime_error(std::string(value.error().code));
    }
    return std::move(value).value();
}

// One stored order line. Only quantity is editable by a customer.
struct OrderDesk {
    std::uint64_t id = 8172;
    std::int64_t version = 3;
    std::int32_t quantity = 2;

    OrderItem load(Memory r) const {
        CompactRow row(std::allocator_arg, Allocator(r));
        row.insert("id", Value(r, id));
        row.insert("version", Value(r, version));
        row.insert("quantity", Value(r, quantity));
        return OrderItem(std::allocator_arg, Allocator(r), std::move(row));
    }

    void save(const OrderItem& edit) {
        auto* previous_version = edit.row.get("version");
        if (edit.id_value().try_u64() != id || !previous_version ||
            previous_version->try_i64() != version) {
            throw std::runtime_error("The order line has changed. Reload it before editing.");
        }
        auto* field = edit.row.get("quantity");
        auto next = field ? field->try_i64() : std::nullopt;
        if (!next || *next < 1 || *next > std::numeric_limits<std::int32_t>::max()) {
            throw std::invalid_argument("Quantity must be a positive 32-bit integer");
        }
        quantity = static_cast<std::int32_t>(*next);
        ++version;
    }
};
}

int main(int argc, char** argv) {
    try {
        const auto quantity = requested_quantity(argc, argv);
        configure_demo_key();
        GlobalContext global;
        ref::Configuration(global).enable_default().install();
        UserContext user_context(global);
        order_item_edit::install(user_context);
        auto r = user_context.memory_resource();

        OrderDesk store;
        auto loaded = result(ref::write(user_context, store.load(r)));
        std::cout << "Loaded: " << loaded << '\n';

        // The client edits its copy of the response, keeping the reference.
        auto cart = Json::parse(r, loaded).value();
        std::get<Json::Object>(cart.data).at("quantity") = Json(r, quantity);
        auto submitted = cart.dump(r);
        std::cout << "Submitted: " << submitted << '\n';

        store.save(result(ref::read<OrderItem>(user_context, submitted)));
        auto saved = result(ref::write(user_context, store.load(r)));
        std::cout << "Saved: " << saved << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
