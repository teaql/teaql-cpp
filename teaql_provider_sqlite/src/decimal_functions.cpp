#include <teaql/provider_sqlite/detail/decimal_functions.hpp>
#include <teaql/provider_sqlite/native_diagnostics.hpp>
#include <teaql/core/detail/decimal_parse.hpp>
#include <sqlite3.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <limits>
#include <type_traits>

namespace teaql::detail {
namespace {
constexpr int flags = SQLITE_UTF8 | SQLITE_DETERMINISTIC;
constexpr std::uint32_t powers[]{
    1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000, 1000000000};

struct DecimalText {
    std::array<char, 33> bytes{};
    std::size_t size = 0;

    std::string_view view() const noexcept {
        return {bytes.data(), size};
    }
};

DecimalText decimal_text(const Decimal& value) noexcept {
    DecimalText result;
    if (value.is_sign_negative()) {
        result.bytes[result.size++] = '-';
    }
    // Core's ArrayString carrier intentionally contains unsigned characters.
    const auto magnitude = value.array_string();
    std::copy(magnitude.view().begin(), magnitude.view().end(), result.bytes.begin() + result.size);
    result.size += magnitude.size();
    return result;
}

int compare_decimal(
    void*, int left_size, const void* left_data, int right_size, const void* right_data) noexcept {
    const std::string_view left(static_cast<const char*>(left_data),
                                static_cast<std::size_t>(left_size));
    const std::string_view right(static_cast<const char*>(right_data),
                                 static_cast<std::size_t>(right_size));
    const auto a = Decimal::parse(left);
    const auto b = Decimal::parse(right);
    if (a && b) {
        const auto order = *a <=> *b;
        return order < 0 ? -1 : order > 0 ? 1 : 0;
    }
    const auto order = left.compare(right);
    return order < 0 ? -1 : order > 0 ? 1 : 0;
}

void valid_decimal(sqlite3_context* context, int, sqlite3_value** values) noexcept {
    if (sqlite3_value_type(values[0]) != SQLITE_TEXT) {
        sqlite3_result_int(context, 0);
        return;
    }
    const auto* data = sqlite3_value_text(values[0]);
    if (!data) {
        sqlite3_result_error_nomem(context);
        return;
    }
    const std::string_view text(reinterpret_cast<const char*>(data),
                                static_cast<std::size_t>(sqlite3_value_bytes(values[0])));
    const auto value = Decimal::parse(text);
    sqlite3_result_int(context, value && decimal_text(*value).view() == text);
}

// SQLite owns the aggregate's byte carrier. The initialized byte distinguishes
// its zeroed storage from a live, trivially copyable state with a native pointer.
// Limbs are an exclusively owned native resource, never Context data or an arena.
struct Total {
    std::uint8_t initialized = 1;
    std::uint8_t present = 0;
    std::uint8_t failed = 0;
    std::uint8_t negative = 0;
    unsigned scale = 0;
    std::size_t size = 0;
    std::size_t capacity = 0;
    std::uint32_t* limbs = nullptr;
};

static_assert(std::is_trivially_copyable_v<Total>);

Total load(const void* storage) noexcept {
    Total state;
    if (*static_cast<const unsigned char*>(storage)) {
        std::memcpy(&state, storage, sizeof(state));
    }
    return state;
}

void store(void* storage, const Total& state) noexcept {
    std::memcpy(storage, &state, sizeof(state));
}

void release(Total& state) noexcept {
    sqlite3_free(state.limbs);
    state.limbs = nullptr;
    state.size = state.capacity = 0;
}

void fail(sqlite3_context* context, void* storage, Total& state, const char* message) noexcept {
    release(state);
    state.failed = 1;
    store(storage, state);
    sqlite3_result_error(context, message, -1);
}

void no_memory(sqlite3_context* context, void* storage, Total& state) noexcept {
    release(state);
    state.failed = 1;
    store(storage, state);
    sqlite3_result_error_nomem(context);
}

bool reserve(Total& state, std::size_t needed) noexcept {
    if (needed <= state.capacity) {
        return true;
    }
    const auto limit = std::numeric_limits<sqlite3_uint64>::max() / sizeof(std::uint32_t);
    if (needed > limit) {
        return false;
    }
    auto capacity = std::max<std::size_t>(state.capacity, 4);
    while (capacity < needed) {
        if (capacity > std::numeric_limits<std::size_t>::max() / 2 || capacity > limit / 2) {
            capacity = needed;
            break;
        }
        capacity *= 2;
    }
    auto* next = sqlite3_realloc64(state.limbs,
                                   static_cast<sqlite3_uint64>(capacity) * sizeof(std::uint32_t));
    if (!next) {
        return false;
    }
    state.limbs = static_cast<std::uint32_t*>(next);
    state.capacity = capacity;
    return true;
}

std::uint32_t multiply(std::uint32_t* limbs, std::size_t size, std::uint32_t factor) noexcept {
    std::uint64_t carry = 0;
    for (std::size_t index = 0; index < size; ++index) {
        const auto product = static_cast<std::uint64_t>(limbs[index]) * factor + carry;
        limbs[index] = static_cast<std::uint32_t>(product);
        carry = product >> 32;
    }
    return static_cast<std::uint32_t>(carry);
}

bool align(Total& state, unsigned scale) noexcept {
    auto shift = scale - state.scale;
    const auto extra = (shift + 8) / 9;
    if (state.size > std::numeric_limits<std::size_t>::max() - extra ||
        (state.size && !reserve(state, state.size + extra))) {
        return false;
    }
    while (shift) {
        const auto digits = std::min(shift, 9U);
        const auto carry = multiply(state.limbs, state.size, powers[digits]);
        if (carry) {
            state.limbs[state.size++] = carry;
        }
        shift -= digits;
    }
    state.scale = scale;
    return true;
}

void trim(Total& state) noexcept {
    while (state.size && state.limbs[state.size - 1] == 0) {
        --state.size;
    }
    if (!state.size) {
        state.negative = 0;
    }
}

bool add(Total& state, const Decimal& value) noexcept {
    if (value.scale() > state.scale && !align(state, value.scale())) {
        return false;
    }
    // 96 input bits plus at most 28 decimal places fit in six 32-bit limbs.
    std::array<std::uint32_t, 7> input{};
    std::copy(value.coefficient().begin(), value.coefficient().end(), input.begin());
    std::size_t count = 3;
    while (count && input[count - 1] == 0) {
        --count;
    }
    auto shift = state.scale - value.scale();
    while (shift) {
        const auto digits = std::min(shift, 9U);
        const auto carry = multiply(input.data(), count, powers[digits]);
        if (carry) {
            if (count == input.size()) {
                return false;
            }
            input[count++] = carry;
        }
        shift -= digits;
    }
    if (!count) {
        state.present = 1;
        return true;
    }
    const auto length = std::max(state.size, count);
    if (length == std::numeric_limits<std::size_t>::max() || !reserve(state, length + 1)) {
        return false;
    }
    const auto accumulate_decimal = [&]() {
        if (!state.size || state.negative == value.is_sign_negative()) {
            std::uint64_t carry = 0;
            for (std::size_t index = 0; index < length; ++index) {
                const auto sum =
                    (index < state.size ? static_cast<std::uint64_t>(state.limbs[index]) : 0) +
                    (index < count ? static_cast<std::uint64_t>(input[index]) : 0) + carry;
                state.limbs[index] = static_cast<std::uint32_t>(sum);
                carry = sum >> 32;
            }
            state.size = length;
            if (carry) {
                state.limbs[state.size++] = static_cast<std::uint32_t>(carry);
            }
            state.negative = value.is_sign_negative();
            return;
        }
        bool other_larger = count > state.size;
        if (count == state.size) {
            for (std::size_t index = count; index-- > 0;) {
                if (input[index] != state.limbs[index]) {
                    other_larger = input[index] > state.limbs[index];
                    break;
                }
            }
        }
        std::uint64_t borrow = 0;
        for (std::size_t index = 0; index < length; ++index) {
            const std::uint64_t current = index < state.size ? state.limbs[index] : 0;
            const std::uint64_t other = index < count ? input[index] : 0;
            const auto left = other_larger ? other : current;
            const auto right = (other_larger ? current : other) + borrow;
            state.limbs[index] = static_cast<std::uint32_t>(left - right);
            borrow = left < right;
        }
        state.size = length;
        if (other_larger) {
            state.negative = value.is_sign_negative();
        }
        trim(state);
    };
    accumulate_decimal();
    state.present = 1;
    return true;
}

void utf8_failure(sqlite3_context* context,
                  void* storage,
                  Total& state,
                  const SqliteUtf8Error& error) noexcept {
    char buffer[160];
    char* cursor = buffer;
    auto text = [&](std::string_view value) {
        cursor = std::copy(value.begin(), value.end(), cursor);
    };
    auto number = [&](std::size_t value) {
        cursor = std::to_chars(cursor, buffer + sizeof(buffer) - 1, value).ptr;
    };
    const auto report_decimal_error = [&]() {
        if (const auto length = error.error_len()) {
            text("invalid utf-8 sequence of ");
            number(*length);
            text(" bytes from index ");
            return;
        }
        text("incomplete utf-8 byte sequence from index ");
    };
    report_decimal_error();
    number(error.valid_up_to());
    text(" at index 0");
    *cursor = '\0';
    fail(context, storage, state, buffer);
}

void sum_step(sqlite3_context* context, int, sqlite3_value** values) noexcept {
    const auto kind = sqlite3_value_type(values[0]);
    if (kind == SQLITE_NULL) {
        return;
    }
    auto* storage = sqlite3_aggregate_context(context, sizeof(Total));
    if (!storage) {
        sqlite3_result_error_nomem(context);
        return;
    }
    auto state = load(storage);
    if (state.failed) {
        return;
    }
    if (kind != SQLITE_TEXT) {
        fail(context,
             storage,
             state,
             kind == SQLITE_INTEGER ? "Invalid function parameter type Integer at index 0"
             : kind == SQLITE_FLOAT ? "Invalid function parameter type Real at index 0"
                                    : "Invalid function parameter type Blob at index 0");
        return;
    }
    const auto* data = sqlite3_value_text(values[0]);
    if (!data) {
        no_memory(context, storage, state);
        return;
    }
    const std::string_view text(reinterpret_cast<const char*>(data),
                                static_cast<std::size_t>(sqlite3_value_bytes(values[0])));
    if (const auto invalid = SqliteUtf8Error::validate(text)) {
        utf8_failure(context, storage, state, *invalid);
        return;
    }
    const auto value = parse_decimal_exact(text);
    if (!value) {
        fail(context, storage, state, "invalid decimal text");
        return;
    }
    if (!add(state, *value)) {
        no_memory(context, storage, state);
        return;
    }
    store(storage, state);
}

unsigned divide_ten(Total& state, bool write) noexcept {
    std::uint64_t remainder = 0;
    for (std::size_t index = state.size; index-- > 0;) {
        const auto value = (remainder << 32) | state.limbs[index];
        if (write) {
            state.limbs[index] = static_cast<std::uint32_t>(value / 10);
        }
        remainder = value % 10;
    }
    if (write) {
        trim(state);
    }
    return static_cast<unsigned>(remainder);
}

void sum_final(sqlite3_context* context) noexcept {
    auto* storage = sqlite3_aggregate_context(context, 0);
    if (!storage) {
        sqlite3_result_null(context);
        return;
    }
    auto state = load(storage);
    if (state.failed || !state.present) {
        release(state);
        store(storage, state);
        return;
    }
    if (state.size > 3) {
        while (state.scale && divide_ten(state, false) == 0) {
            divide_ten(state, true);
            --state.scale;
        }
    }
    if (state.size > 3) {
        fail(context, storage, state, "decimal sum exceeds runtime precision");
        return;
    }
    std::array<std::uint32_t, 3> coefficient{};
    if (state.size) {
        std::copy_n(state.limbs, state.size, coefficient.begin());
    }
    const auto result = Decimal::from_parts(coefficient, state.negative != 0, state.scale);
    if (!result) {
        fail(context, storage, state, "decimal sum exceeds runtime precision");
        return;
    }
    const auto text = decimal_text(*result);
    sqlite3_result_text(context, text.view().data(), static_cast<int>(text.size), SQLITE_TRANSIENT);
    release(state);
    store(storage, state);
}
}

int register_sqlite_decimal_functions(sqlite3& connection) noexcept {
    auto code = sqlite3_create_collation_v2(
        &connection, "TEAQL_DECIMAL", SQLITE_UTF8, nullptr, compare_decimal, nullptr);
    if (code == SQLITE_OK) {
        code = sqlite3_create_function_v2(&connection,
                                          "teaql_decimal_valid",
                                          1,
                                          flags,
                                          nullptr,
                                          valid_decimal,
                                          nullptr,
                                          nullptr,
                                          nullptr);
    }
    if (code == SQLITE_OK) {
        code = sqlite3_create_function_v2(&connection,
                                          "teaql_decimal_sum",
                                          1,
                                          flags,
                                          nullptr,
                                          nullptr,
                                          sum_step,
                                          sum_final,
                                          nullptr);
    }
    return code;
}
}
