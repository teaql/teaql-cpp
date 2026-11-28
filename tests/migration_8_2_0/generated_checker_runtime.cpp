#include <teaql/runtime/generated_checker.hpp>
#include <iostream>
#include <limits>

using namespace teaql;

namespace {
void require(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    const auto location = ObjectLocation::root(r).member("probe_list").element(2);
    EntityValues values(std::allocator_arg, Allocator(r));
    CheckResults results(r);
    values.insert_named("name", Value(r, "\xc3\xa9\xf0\x9f\x90\xbe"));
    GeneratedFieldChecks::check_string_bounds(values, "name", 3, 1, location, results);
    require(results.size() == 2 && results[0].rule == CheckRule::MinStringLength &&
                results[1].rule == CheckRule::MaxStringLength &&
                results[0].location.instance_path(r) == "/probeList/2/name",
            "String bounds retain Unicode scalar length, order and canonical locations");
    results.clear();
    values.insert_named("score", Value(r, std::int64_t(-3)));
    GeneratedFieldChecks::check_numeric_bounds<std::int64_t>(
        values, "score", -2, 4, location, results);
    require(results.size() == 1 && results[0].rule == CheckRule::Min &&
                results[0].input_value->try_i64() == -3 && results[0].system_value->try_i64() == -2,
            "Signed bounds retain their actual Value carriers");
    results.clear();
    values.insert_named("identity", Value(r, std::numeric_limits<std::uint64_t>::max()));
    GeneratedFieldChecks::check_numeric_bounds<std::uint64_t>(
        values, "identity", std::nullopt, std::uint64_t(7), location, results);
    require(results.size() == 1 &&
                results[0].input_value->try_u64() == std::numeric_limits<std::uint64_t>::max(),
            "Unsigned bounds do not pass through a signed or floating-point carrier");
    results.clear();
    values.insert_named("float_value", Value(r, 1.0));
    GeneratedFieldChecks::check_numeric_bounds<float>(
        values, "float_value", 1.1F, std::nullopt, location, results);
    require(results.size() == 1 && results[0].system_value->try_f64() == double(1.1F),
            "Float findings widen the rounded Float bound exactly as Rust does");
    results.clear();
    values.insert_named("float_value", Value(r, 1.09999999));
    GeneratedFieldChecks::check_numeric_bounds<float>(
        values, "float_value", 1.1F, std::nullopt, location, results);
    require(results.empty(), "Float bounds compare after narrowing the source value");
    values.insert_named("float_value", Value(r, std::numeric_limits<double>::infinity()));
    GeneratedFieldChecks::check_numeric_bounds<float>(
        values, "float_value", 1.1F, 2.2F, location, results);
    values.insert_named("float_value", Value(r, std::numeric_limits<double>::max()));
    GeneratedFieldChecks::check_numeric_bounds<float>(
        values, "float_value", 1.1F, 2.2F, location, results);
    require(results.empty(), "Nonfinite reads and Float overflow do not manufacture bounds");
    values.insert_named("amount", Value(r, *Decimal::parse("-5.50")));
    GeneratedFieldChecks::check_numeric_bounds<Decimal>(
        values, "amount", *Decimal::parse("-5.4"), *Decimal::parse("10"), location, results);
    require(results.size() == 1 &&
                results[0].input_value->try_decimal() == Decimal::parse("-5.50") &&
                results[0].system_value->try_decimal() == Decimal::parse("-5.4"),
            "Decimal bounds retain exact decimal operands");
    results.clear();
    values.insert_named("score", Value(r));
    GeneratedFieldChecks::check_numeric_bounds<std::int64_t>(
        values, "score", -2, 4, location, results);
    GeneratedFieldChecks::check_string_bounds(values, "absent", 1, 2, location, results);
    require(results.empty(), "Omitted and NULL values are not materialized into bounded defaults");
    static constexpr std::array<std::string_view, 1> managed{"stamp"};
    FieldSet dirty(r);
    const FieldSet* missing = nullptr;
    require(GeneratedFieldChecks::direct_fix_eligible(CheckObjectStatus::Create, missing, managed),
            "Create is eligible without dirty metadata");
    require(!GeneratedFieldChecks::direct_fix_eligible(CheckObjectStatus::Update, missing, managed),
            "An ordinary direct update without dirty fields is not eligible");
    for (std::string_view field : {"id", "version", "_internal", "stamp"}) {
        dirty.emplace(field);
    }
    require(!GeneratedFieldChecks::direct_fix_eligible(CheckObjectStatus::Update, &dirty, managed),
            "Identity, runtime and declared managed fields do not trigger direct Fix");
    dirty.emplace("custom_note");
    require(GeneratedFieldChecks::direct_fix_eligible(CheckObjectStatus::Update, &dirty, managed),
            "The direct generated entry retains its source-defined custom-field distinction");
    std::cout << "Shared generated Checker bounds and direct eligibility passed\n";
}
