#include <teaql/runtime/inmemory_query_error.hpp>

namespace teaql {
std::string_view inmemory_query_error_code(InMemoryQueryErrorKind kind) noexcept {
    switch (kind) {
    case InMemoryQueryErrorKind::NonNumericValue:
        return "MEMORY_SUM_NON_NUMERIC";
    case InMemoryQueryErrorKind::MixedFloatingAndExact:
        return "MEMORY_SUM_MIXED_NUMERIC_DOMAINS";
    case InMemoryQueryErrorKind::NonFiniteValue:
        return "MEMORY_SUM_NON_FINITE";
    case InMemoryQueryErrorKind::NumericOverflow:
        return "MEMORY_SUM_OVERFLOW";
    case InMemoryQueryErrorKind::DecimalPrecisionLoss:
        return "MEMORY_SUM_PRECISION_LOSS";
    }
    return {};
}

String InMemoryQueryError::to_string(Memory destination) const {
    String result(code(), destination);
    result += ": SUM(";
    result += field;
    result += ") AS ";
    result += alias;
    return result;
}
}
