#include <teaql/provider_sqlite/detail/statistical_functions.hpp>
#include <sqlite3.h>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>

namespace teaql::detail {
namespace {
constexpr double word = 4294967296.0;
constexpr int flags = SQLITE_UTF8 | SQLITE_DETERMINISTIC;

// SQLite owns zero-initialized byte storage until aggregate execution ends.
// Copy numeric representations instead of assuming a live/aligned C++ object
// inside that native storage. No Context pointers or row buffers are retained.
struct Moments {
    std::uint64_t count;
    std::int64_t integer_origin;
    double real_origin;
    double mean;
    double m2;
    std::uint8_t origin_kind;
    std::uint8_t failed;
};

struct Bits {
    std::int64_t value;
    std::uint8_t present;
    std::uint8_t failed;
};

static_assert(std::numeric_limits<double>::is_iec559 && sizeof(double) == 8);
static_assert(std::is_trivially_copyable_v<Moments> && std::is_trivially_copyable_v<Bits>);

template <class State>
State load(const void* storage) noexcept {
    State state;
    std::memcpy(&state, storage, sizeof(state));
    return state;
}

template <class State>
void fail(sqlite3_context* context, void* storage, State state, const char* message) noexcept {
    state.failed = 1;
    std::memcpy(storage, &state, sizeof(state));
    sqlite3_result_error(context, message, -1);
}

struct Parts {
    double high;
    double low;
};

Parts parts(std::int64_t value) noexcept {
    const auto bits = static_cast<std::uint64_t>(value);
    const auto high = std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(bits >> 32));
    return {static_cast<double>(high), static_cast<double>(static_cast<std::uint32_t>(bits))};
}

double centered(sqlite3_value* value, int kind, const Moments& state) noexcept {
    if (kind == SQLITE_INTEGER) {
        const auto current = parts(sqlite3_value_int64(value));
        if (state.origin_kind == SQLITE_INTEGER) {
            const auto origin = parts(state.integer_origin);
            return (current.high - origin.high) * word + (current.low - origin.low);
        }
        return (current.high * word - state.real_origin) + current.low;
    }
    const auto current = sqlite3_value_double(value);
    if (state.origin_kind == SQLITE_INTEGER) {
        const auto origin = parts(state.integer_origin);
        return (current - origin.high * word) - origin.low;
    }
    return current - state.real_origin;
}

void moments_step(sqlite3_context* context, int, sqlite3_value** values) noexcept {
    const auto kind = sqlite3_value_type(values[0]);
    if (kind == SQLITE_NULL) {
        return;
    }
    auto* storage = sqlite3_aggregate_context(context, sizeof(Moments));
    if (!storage) {
        sqlite3_result_error_nomem(context);
        return;
    }
    auto state = load<Moments>(storage);
    if (state.failed) {
        return;
    }
    if (kind != SQLITE_INTEGER &&
        (kind != SQLITE_FLOAT || !std::isfinite(sqlite3_value_double(values[0])))) {
        fail(context,
             storage,
             state,
             "SQLite statistical aggregate requires finite INTEGER or REAL values");
        return;
    }
    if (!state.origin_kind) {
        state.origin_kind = static_cast<std::uint8_t>(kind);
        const auto initialize_origin = [&]() {
            if (kind == SQLITE_INTEGER) {
                state.integer_origin = sqlite3_value_int64(values[0]);
                return;
            }
            state.real_origin = sqlite3_value_double(values[0]);
        };
        initialize_origin();
    }
    const auto value = centered(values[0], kind, state);
    if (state.count == std::numeric_limits<std::uint64_t>::max()) {
        fail(context, storage, state, "SQLite statistical count overflow");
        return;
    }
    ++state.count;
    const auto delta = value - state.mean;
    const auto mean = state.mean + delta / static_cast<double>(state.count);
    const auto m2 = state.m2 + delta * (value - mean);
    if (!std::isfinite(value) || !std::isfinite(mean) || !std::isfinite(m2) || m2 < 0.0) {
        fail(context, storage, state, "SQLite statistical aggregate exceeds finite numeric range");
        return;
    }
    state.mean = mean;
    state.m2 = m2;
    std::memcpy(storage, &state, sizeof(state));
}

template <bool Population, bool SquareRoot>
void moments_final(sqlite3_context* context) noexcept {
    const auto* storage = sqlite3_aggregate_context(context, 0);
    if (!storage) {
        sqlite3_result_null(context);
        return;
    }
    const auto state = load<Moments>(storage);
    if (state.failed) {
        return;
    }
    if (state.count == 0 || (!Population && state.count < 2)) {
        sqlite3_result_null(context);
        return;
    }
    const auto denominator = Population ? state.count : state.count - 1;
    const auto variance = state.m2 / static_cast<double>(denominator);
    sqlite3_result_double(context, SquareRoot ? std::sqrt(variance) : variance);
}

enum class BitOperation { And, Or, Xor };

template <BitOperation Operation>
void bits_step(sqlite3_context* context, int, sqlite3_value** values) noexcept {
    const auto kind = sqlite3_value_type(values[0]);
    if (kind == SQLITE_NULL) {
        return;
    }
    auto* storage = sqlite3_aggregate_context(context, sizeof(Bits));
    if (!storage) {
        sqlite3_result_error_nomem(context);
        return;
    }
    auto state = load<Bits>(storage);
    if (state.failed) {
        return;
    }
    if (kind != SQLITE_INTEGER) {
        fail(context, storage, state, "SQLite bitwise aggregate requires INTEGER values");
        return;
    }
    const auto next = sqlite3_value_int64(values[0]);
    const auto accumulate_bits = [&] {
        if (!state.present) {
            state.value = next;
            state.present = 1;
            return;
        }
        if constexpr (Operation == BitOperation::And) {
            state.value &= next;
            return;
        }
        if constexpr (Operation == BitOperation::Or) {
            state.value |= next;
            return;
        }
        state.value ^= next;
    };
    accumulate_bits();
    std::memcpy(storage, &state, sizeof(state));
}

void bits_final(sqlite3_context* context) noexcept {
    const auto* storage = sqlite3_aggregate_context(context, 0);
    if (!storage) {
        sqlite3_result_null(context);
        return;
    }
    const auto state = load<Bits>(storage);
    if (state.failed) {
        return;
    }
    if (state.present) {
        sqlite3_result_int64(context, state.value);
        return;
    }
    sqlite3_result_null(context);
}

struct Function {
    const char* name;
    void (*step)(sqlite3_context*, int, sqlite3_value**);
    void (*finish)(sqlite3_context*);
};
}

int register_sqlite_statistical_functions(sqlite3& connection) noexcept {
    constexpr Function functions[]{
        {"stddev", moments_step, moments_final<false, true>},
        {"stddev_samp", moments_step, moments_final<false, true>},
        {"stddev_pop", moments_step, moments_final<true, true>},
        {"var_samp", moments_step, moments_final<false, false>},
        {"var_pop", moments_step, moments_final<true, false>},
        {"bit_and", bits_step<BitOperation::And>, bits_final},
        {"bit_or", bits_step<BitOperation::Or>, bits_final},
        {"bit_xor", bits_step<BitOperation::Xor>, bits_final},
    };
    for (const auto& function : functions) {
        const auto code = sqlite3_create_function_v2(&connection,
                                                     function.name,
                                                     1,
                                                     flags,
                                                     nullptr,
                                                     nullptr,
                                                     function.step,
                                                     function.finish,
                                                     nullptr);
        if (code != SQLITE_OK) {
            return code;
        }
    }
    return SQLITE_OK;
}
}
