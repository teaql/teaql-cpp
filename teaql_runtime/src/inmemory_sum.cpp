#include <teaql/runtime/detail/inmemory_sum.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace teaql::detail {
namespace {
// A 96-bit coefficient aligned by an encoded 8-bit Decimal scale needs fewer
// than 944 bits. At most SIZE_MAX contributing rows add at most 64 bits.
// 1024 bits therefore retain every possible prefix exactly on supported 32/64
// bit targets, including cancellation. All limb arithmetic fits uint64_t.
struct SumCoefficient {
    static_assert(std::numeric_limits<std::size_t>::digits <= 64);
    static_assert(std::numeric_limits<unsigned char>::digits == 8);
    std::array<std::uint32_t, 32> words{};
    bool negative = false;

    static SumCoefficient integer(std::uint64_t magnitude, bool negative = false) {
        SumCoefficient result;
        result.words[0] = static_cast<std::uint32_t>(magnitude);
        result.words[1] = static_cast<std::uint32_t>(magnitude >> 32);
        result.negative = negative && magnitude != 0;
        return result;
    }

    static SumCoefficient decimal(const UnpackedDecimal& value) {
        SumCoefficient result;
        result.words[0] = value.lo;
        result.words[1] = value.mid;
        result.words[2] = value.hi;
        result.negative = value.negative && !result.zero();
        return result;
    }

    bool zero() const {
        return std::ranges::all_of(words, [](auto word) {
            return word == 0;
        });
    }

    int compare_magnitude(const SumCoefficient& other) const {
        for (std::size_t i = words.size(); i != 0; --i) {
            if (words[i - 1] != other.words[i - 1]) {
                return words[i - 1] < other.words[i - 1] ? -1 : 1;
            }
        }
        return 0;
    }

    bool times_ten() {
        std::uint64_t carry = 0;
        for (auto& word : words) {
            auto value = std::uint64_t(word) * 10 + carry;
            word = static_cast<std::uint32_t>(value);
            carry = value >> 32;
        }
        return carry == 0;
    }

    bool raise_scale(unsigned difference) {
        for (unsigned i = 0; i < difference; ++i) {
            if (!times_ten()) {
                return false;
            }
        }
        return true;
    }

    void subtract_magnitude(const SumCoefficient& other) {
        std::uint64_t borrow = 0;
        for (std::size_t i = 0; i < words.size(); ++i) {
            auto left = std::uint64_t(words[i]);
            auto right = std::uint64_t(other.words[i]) + borrow;
            words[i] = static_cast<std::uint32_t>(left - right);
            borrow = left < right;
        }
    }

    bool add(const SumCoefficient& other) {
        if (negative == other.negative) {
            std::uint64_t carry = 0;
            for (std::size_t i = 0; i < words.size(); ++i) {
                auto value = std::uint64_t(words[i]) + other.words[i] + carry;
                words[i] = static_cast<std::uint32_t>(value);
                carry = value >> 32;
            }
            return carry == 0;
        }
        const auto combine_magnitudes = [&]() {
            if (compare_magnitude(other) < 0) {
                auto result = other;
                result.subtract_magnitude(*this);
                *this = result;
                return;
            }
            subtract_magnitude(other);
        };
        combine_magnitudes();
        if (zero()) {
            negative = false;
        }
        return true;
    }

    std::uint32_t divide_ten() {
        std::uint64_t remainder = 0;
        for (std::size_t i = words.size(); i != 0; --i) {
            auto value = (remainder << 32) | words[i - 1];
            words[i - 1] = static_cast<std::uint32_t>(value / 10);
            remainder = value % 10;
        }
        return static_cast<std::uint32_t>(remainder);
    }

    bool fits_decimal() const {
        return std::all_of(words.begin() + 3, words.end(), [](auto word) {
            return word == 0;
        });
    }

    std::optional<std::uint64_t> magnitude_u64() const {
        if (!std::all_of(words.begin() + 2, words.end(), [](auto word) {
                return word == 0;
            })) {
            return {};
        }
        return std::uint64_t(words[0]) | (std::uint64_t(words[1]) << 32);
    }
};

enum class SumDomain { Signed, Unsigned, Decimal, Floating };
}

Result<Value, InMemoryQueryError> exact_memory_sum(Memory destination,
                                                   const Aggregate& aggregate,
                                                   std::span<const CompactRow> rows,
                                                   std::span<const std::size_t> indices) {
    using R = Result<Value, InMemoryQueryError>;
    using Kind = InMemoryQueryErrorKind;
    auto fail = [&](Kind kind) {
        return R::err(destination,
                      InMemoryQueryError(std::allocator_arg,
                                         Allocator(destination),
                                         aggregate.field,
                                         aggregate.alias,
                                         kind));
    };
    std::optional<SumDomain> domain;
    SumCoefficient coefficient;
    unsigned scale = 0;
    double floating = 0.0;
    for (auto index : indices) {
        const auto* value = rows[index].get(aggregate.field);
        if (!value || std::holds_alternative<std::monostate>(value->data)) {
            continue;
        }
        if (const auto* number = std::get_if<double>(&value->data)) {
            if (!std::isfinite(*number)) {
                return fail(Kind::NonFiniteValue);
            }
            if (domain && *domain != SumDomain::Floating) {
                return fail(Kind::MixedFloatingAndExact);
            }
            domain = SumDomain::Floating;
            floating += *number;
            if (!std::isfinite(floating)) {
                return fail(Kind::NumericOverflow);
            }
            continue;
        }
        SumCoefficient next;
        unsigned next_scale = 0;
        SumDomain incoming;
        const auto read_coefficient = [&]() -> std::optional<Result<Value, InMemoryQueryError>> {
            if (const auto* number = std::get_if<std::int64_t>(&value->data)) {
                auto magnitude = *number < 0 ? std::uint64_t(0) - std::uint64_t(*number)
                                             : std::uint64_t(*number);
                next = SumCoefficient::integer(magnitude, *number < 0);
                incoming = SumDomain::Signed;
                return {};
            }
            if (const auto* number = std::get_if<std::uint64_t>(&value->data)) {
                next = SumCoefficient::integer(*number);
                incoming = SumDomain::Unsigned;
                return {};
            }
            if (const auto* number = std::get_if<Decimal>(&value->data)) {
                auto unpacked = number->unpack();
                next = SumCoefficient::decimal(unpacked);
                next_scale = unpacked.scale;
                incoming = SumDomain::Decimal;
                return {};
            }
            return fail(Kind::NonNumericValue);
        };
        if (auto result = read_coefficient()) {
            return std::move(*result);
        }
        if (domain && *domain == SumDomain::Floating) {
            return fail(Kind::MixedFloatingAndExact);
        }
        const auto promote_domain = [&]() {
            if (!domain) {
                domain = incoming;
                return;
            }
            if (*domain != incoming) {
                domain = SumDomain::Decimal;
            }
        };
        promote_domain();
        const auto align_scale = [&] {
            if (next_scale > scale) {
                if (!coefficient.raise_scale(next_scale - scale)) {
                    return false;
                }
                scale = next_scale;
                return true;
            }
            return next.raise_scale(scale - next_scale);
        };
        if (!align_scale()) {
            return fail(Kind::NumericOverflow);
        }
        if (!coefficient.add(next)) {
            return fail(Kind::NumericOverflow);
        }
    }
    if (!domain) {
        return R::ok(destination, Value(destination));
    }
    if (*domain == SumDomain::Floating) {
        return R::ok(destination, Value(destination, floating));
    }
    if (*domain == SumDomain::Signed || *domain == SumDomain::Unsigned) {
        auto magnitude = coefficient.magnitude_u64();
        if (!magnitude) {
            return fail(Kind::NumericOverflow);
        }
        if (*domain == SumDomain::Unsigned) {
            return coefficient.negative ? fail(Kind::NumericOverflow)
                                        : R::ok(destination, Value(destination, *magnitude));
        }
        constexpr std::uint64_t signed_limit = std::uint64_t(1) << 63;
        if (*magnitude > (coefficient.negative ? signed_limit : signed_limit - 1)) {
            return fail(Kind::NumericOverflow);
        }
        auto result = coefficient.negative && *magnitude == signed_limit
                          ? std::numeric_limits<std::int64_t>::min()
                      : coefficient.negative ? -std::int64_t(*magnitude)
                                             : std::int64_t(*magnitude);
        return R::ok(destination, Value(destination, result));
    }
    while (!coefficient.fits_decimal() && scale != 0) {
        auto reduced = coefficient;
        if (reduced.divide_ten() != 0) {
            break;
        }
        coefficient = reduced;
        --scale;
    }
    if (!coefficient.fits_decimal()) {
        auto maximum = SumCoefficient::decimal(Decimal::MAX.unpack());
        if (!maximum.raise_scale(scale)) {
            return fail(Kind::NumericOverflow);
        }
        return fail(coefficient.compare_magnitude(maximum) > 0 ? Kind::NumericOverflow
                                                               : Kind::DecimalPrecisionLoss);
    }
    auto result =
        Decimal::from_parts({coefficient.words[0], coefficient.words[1], coefficient.words[2]},
                            coefficient.negative,
                            scale);
    return result ? R::ok(destination, Value(destination, *result))
                  : fail(Kind::DecimalPrecisionLoss);
}
}
