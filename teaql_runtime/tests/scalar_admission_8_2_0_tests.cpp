#include <teaql/runtime.hpp>
#include <teaql/runtime/detail/graph_fix_scope.hpp>
#include <array>
#include <bit>
#include <cmath>
#include <iostream>
#include <limits>

using namespace teaql;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void same_value(const Value& actual, const Value& before) {
    if (const auto* number = std::get_if<double>(&before.data)) {
        const auto* result = std::get_if<double>(&actual.data);
        check(result &&
                  std::bit_cast<std::uint64_t>(*number) == std::bit_cast<std::uint64_t>(*result),
              "Admission preserves floating carriers, including NaN and signed zero");
    } else {
        check(actual == before, "Admission must not rewrite the caller's scalar");
    }
}

void invalid_scalar(const RuntimeError& error, Memory resource, std::string_view path) {
    check(error.kind() == RuntimeError::Kind::Check && error.check_results().size() == 1,
          "Intrinsic rejection returns one structured Checker finding");
    const auto& result = error.check_results().front();
    check(result.rule == CheckRule::InvalidType && result.entity_type &&
              *result.entity_type == "TypedCarrier" && result.location.model_path(resource) == path,
          "The finding retains its declaring model and canonical field location");
    const auto wire = result.to_wire(resource, JsonFieldNamingProfile::CamelCase);
    check(!wire.input_value && !wire.system_value,
          "Intrinsic diagnostics must not expose rejected scalar payloads");
    check(error.to_string(resource).find("private-invalid-carrier") == String::npos,
          "Private scalar values never appear in the public error message");
}

void metadata(UserContext& user_context, DataType type, bool integer32 = false) {
    auto resource = user_context.memory_resource();
    auto& store = user_context.make<InMemoryMetadataStore>();
    EntityDescriptor descriptor(std::allocator_arg, Allocator(resource), "TypedCarrier");
    auto& property = descriptor.property("scalar_value", type, "legacy scalar column");
    if (integer32) {
        property.integer32();
    }
    descriptor.property("unchanged_required", DataType::Text).not_null();
    store.register_entity(std::move(descriptor));
    user_context.set_metadata(user_context, store);
}

void exact_integers() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    for (auto text : {"0.1",
                      "-0.1",
                      "1.9",
                      "-1.9",
                      "0.0000000000000000000000000001",
                      "9223372036854775807.1",
                      "-9223372036854775808.1",
                      "18446744073709551615.1"}) {
        auto decimal = Decimal::parse(text);
        check(decimal.has_value(), "Fractional boundary fixture parses exactly");
        Value value(resource, *decimal);
        check(!value.try_i64() && !value.try_u64() && !value.try_i32(),
              "Integral Value conversion never truncates a fractional Decimal");
    }
    for (auto number : {INT32_MIN, 0, INT32_MAX}) {
        auto wide = std::int64_t(number);
        check(Value(resource, wide).try_i32() == number &&
                  Value(resource, Decimal::from_i64(wide)).try_i32() == number,
              "Modeled Integer endpoints remain exact for integral and Decimal carriers");
    }
    check(Value(resource, *Decimal::parse("42.000")).try_i32() == 42 &&
              Value(resource, std::uint64_t(INT32_MAX)).try_i32() == INT32_MAX &&
              !Value(resource, std::int64_t(INT32_MAX) + 1).try_i32() &&
              !Value(resource, std::int64_t(INT32_MIN) - 1).try_i32() &&
              !Value(resource, UINT64_MAX).try_i32(),
          "Logical Integer width remains distinct from native 64-bit storage");
    check(!Value(resource, 42.0).try_i32() && !Value(resource, "42").try_i32() &&
              !Value(resource, true).try_i32() && !Value(resource).try_i32(),
          "Integer conversion does not coerce floating, text, Boolean or null carriers");
    check(Value(resource, *Decimal::parse("-9223372036854775808.0")).try_i64() == INT64_MIN &&
              Value(resource, *Decimal::parse("18446744073709551615.0")).try_u64() == UINT64_MAX,
          "Exact 64-bit Decimal endpoints remain admissible");
}

void integer_metadata() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    PropertyDescriptor property(resource, "integer_value", DataType::I64);
    property.integer32();
    PropertyDescriptor copy(std::allocator_arg, Allocator(resource), property);
    check(copy == property && copy.is_int32, "Descriptor copies preserve logical Integer width");
    auto rejected = [](auto&& action) {
        bool caught = false;
        try {
            action();
        } catch (const std::invalid_argument&) {
            caught = true;
        }
        check(caught, "Logical Integer metadata rejects an incompatible carrier or role");
    };
    rejected([&] {
        PropertyDescriptor(resource, "float", DataType::F64).integer32();
    });
    rejected([&] {
        PropertyDescriptor(resource, "id", DataType::I64).id().integer32();
    });
    rejected([&] {
        PropertyDescriptor(resource, "version", DataType::I64).version().integer32();
    });
    rejected([&] {
        property.id();
    });
    rejected([&] {
        property.version();
    });
    check(!property.is_id && !property.is_version,
          "Rejected role changes leave the descriptor's earlier state intact");
}

void checker_case(
    UserContext& user_context, DataType type, Value value, bool invalid, bool integer32 = false) {
    auto resource = value.memory_resource();
    metadata(user_context, type, integer32);
    EntityValues values(std::allocator_arg, Allocator(resource));
    values.fields.emplace(String("scalar_value", resource), Value(resource, value));
    mark_entity_status(values, CheckObjectStatus::Update);
    auto location = ObjectLocation::root(resource).member("line_items").element(2);
    const auto before_size = values.fields.size();
    auto result = user_context.check_and_fix_values_at("TypedCarrier", values, location);
    check(result.is_err() == invalid, "Checker scalar admission matches the modeled domain");
    if (invalid) {
        invalid_scalar(result.error(), resource, "line_items[2].scalar_value");
    }
    check(values.fields.size() == before_size, "Sparse validation must not invent omitted fields");
    same_value(values.fields.at("scalar_value"), value);
}

template <class F>
void scalar_matrix(F&& run) {
    GlobalContext global;
    auto visit = [&](DataType type, auto input, bool invalid, bool integer32 = false) {
        auto user_context = global.make_user_context();
        auto resource = user_context->memory_resource();
        run(*user_context, type, Value(resource, input), invalid, integer32);
    };
    visit(DataType::Bool, true, false);
    visit(DataType::Bool, false, false);
    visit(DataType::Bool, std::int64_t(1), true);
    visit(DataType::Bool, "private-invalid-carrier", true);
    visit(DataType::I64, std::int64_t(INT64_MIN), false);
    visit(DataType::I64, std::int64_t(INT64_MAX), false);
    visit(DataType::I64, 1.5, true);
    visit(DataType::I64, *Decimal::parse("42.000"), false);
    visit(DataType::I64, *Decimal::parse("42.1"), true);
    visit(DataType::U64, UINT64_MAX, false);
    visit(DataType::U64, std::int64_t(-1), true);
    visit(DataType::I64, std::int64_t(INT32_MIN), false, true);
    visit(DataType::I64, std::int64_t(INT32_MAX), false, true);
    visit(DataType::I64, std::int64_t(INT32_MIN) - 1, true, true);
    visit(DataType::I64, std::int64_t(INT32_MAX) + 1, true, true);
    visit(DataType::F64, -0.0, false);
    visit(DataType::F64, std::numeric_limits<double>::max(), false);
    visit(DataType::F64, std::numeric_limits<double>::quiet_NaN(), true);
    visit(DataType::F64, std::numeric_limits<double>::infinity(), true);
    visit(DataType::F64, -std::numeric_limits<double>::infinity(), true);
    for (auto type : {DataType::Bool, DataType::I64, DataType::U64, DataType::F64}) {
        visit(type, nullptr, false);
    }
    check(global.live_user_bytes() == 0, "Every scalar case releases its complete Context arena");
}

class CountingPolicy final : public MutationPolicy {
public:
    using allocator_type = Allocator;

    CountingPolicy(std::allocator_arg_t, Allocator) {}

    mutable unsigned calls = 0;

    MutationPolicyIdentity identity(Memory resource) const override {
        return MutationPolicyIdentity(std::allocator_arg, Allocator(resource), "scalar", "1", "v1");
    }

    MutationDecision
    review(Memory resource, const UserContext&, const MutationPlan&) const override {
        ++calls;
        return MutationDecision::allow(resource);
    }
};

void final_plan_case(
    UserContext& user_context, DataType type, Value value, bool invalid, bool integer32) {
    auto resource = user_context.memory_resource();
    metadata(user_context, type, integer32);
    auto& policy = user_context.make<CountingPolicy>();
    unsigned resolutions = 0;
    auto registry = user_context.make_ref<FunctionMutationPolicyRegistry>(
        [&](Memory destination, std::string_view) -> std::optional<MutationPolicyBorrow> {
            ++resolutions;
            return MutationPolicyBorrow(std::allocator_arg,
                                        Allocator(destination),
                                        policy,
                                        detail::resource_arena(resource));
        });
    user_context.set_mutation_policy_registry(registry);
    MutationPlan plan(std::allocator_arg, Allocator(resource));
    plan.execution_id = "scalar-admission";
    plan.request_key = "TypedCarrier.saveGraph";
    plan.root_entity_type = "TypedCarrier";
    plan.audit_reason.emplace("Validate final intrinsic carriers", resource);
    EntityKey key(std::allocator_arg, Allocator(resource), "TypedCarrier", Value(resource, 1));
    plan.operations.emplace_back(MutationOperationKind::Update, key);
    plan.operations.back().original_version = 1;
    plan.operations.back().changed_values.emplace(String("scalar_value", resource),
                                                  Value(resource, value));
    auto result = user_context.review_mutation_plan(plan);
    check(result.is_err() == invalid && policy.calls == (invalid ? 0 : 1) &&
              resolutions == (invalid ? 0 : 1),
          "Invalid final values are rejected before customer Policy lookup or execution");
    if (invalid) {
        invalid_scalar(result.error(), resource, "scalar_value");
    }
    check(plan.operations.back().changed_values.size() == 1,
          "Final review does not repeat full-object requiredness on sparse updates");
    same_value(plan.operations.back().changed_values.at("scalar_value"), value);
}

class Repair final : public Checker {
public:
    using allocator_type = Allocator;
    Value fixed;
    mutable unsigned calls = 0;

    Repair(std::allocator_arg_t, Allocator allocator, Value value)
        : fixed(allocator.resource(), std::move(value)) {}

    std::string_view entity() const override {
        return "TypedCarrier";
    }

    void check_and_fix(const UserContext&,
                       EntityValues& values,
                       const ObjectLocation&,
                       CheckResults&) const override {
        ++calls;
        values.fields.insert_or_assign(String("scalar_value", values.memory_resource()),
                                       Value(values.memory_resource(), fixed));
    }
};

void fix_order() {
    for (bool bad_fix : {false, true}) {
        GlobalContext global;
        auto user_context = global.make_user_context();
        auto resource = user_context->memory_resource();
        metadata(*user_context, DataType::F64);
        auto& checker = user_context->make<Repair>(
            Value(resource, bad_fix ? std::numeric_limits<double>::infinity() : 2.5));
        auto& registry = user_context->make<InMemoryCheckerRegistry>();
        registry.register_checker(*user_context, checker);
        user_context->set_checker_registry(*user_context, registry);
        EntityValues values(std::allocator_arg, Allocator(resource));
        values.fields.emplace(String("scalar_value", resource),
                              Value(resource, std::numeric_limits<double>::infinity()));
        values.fields.emplace(String("unchanged_required", resource), Value(resource, "present"));
        auto result = user_context->check_and_fix_values("TypedCarrier", values);
        check(checker.calls == 1 && result.is_err() == bad_fix,
              "Custom Fix gets one chance before final intrinsic admission");
        if (bad_fix) {
            invalid_scalar(result.error(), resource, "scalar_value");
        }
    }
}

void create_payload_case(
    UserContext& user_context, DataType type, Value value, bool invalid, bool integer32) {
    auto resource = user_context.memory_resource();
    metadata(user_context, type, integer32);
    auto& checker = user_context.make<Repair>(Value(resource));
    auto& registry = user_context.make<InMemoryCheckerRegistry>();
    registry.register_checker(user_context, checker);
    user_context.set_checker_registry(user_context, registry);
    EntityValues values(std::allocator_arg, Allocator(resource));
    values.fields.emplace(String("scalar_value", resource), Value(resource, value));
    values.fields.emplace(String("unchanged_required", resource), Value(resource, "present"));
    auto location = ObjectLocation::root(resource).member("new_items").element(3);
    auto result = detail::ContextFixAccess::validate_required_create_payload(
        user_context, "TypedCarrier", values, location);
    check(result.is_err() == invalid && checker.calls == 0,
          "CREATE payload admission applies metadata rules without repeating custom Fix");
    if (invalid) {
        invalid_scalar(result.error(), resource, "new_items[3].scalar_value");
    }
    check(values.fields.size() == 2, "CREATE validation preserves its caller's sparse payload");
    same_value(values.fields.find("scalar_value")->second, value);
}

void integer_json() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto resource = user_context->memory_resource();
    metadata(*user_context, DataType::I64, true);
    const auto& descriptor = *user_context->entity("TypedCarrier");
    detail::JsonReadSession session(*user_context);
    const std::array<std::pair<std::string_view, bool>, 9> cases{{
        {R"({"scalar_value":-2147483648})", false},
        {R"({"scalar_value":2147483647})", false},
        {R"({"scalar_value":0})", false},
        {R"({"scalar_value":null})", false},
        {R"({"scalar_value":-2147483649})", true},
        {R"({"scalar_value":2147483648})", true},
        {R"({"scalar_value":42.5})", true},
        {R"({"scalar_value":"private-invalid-carrier"})", true},
        {R"({"legacy scalar column":2147483648})", true},
    }};
    for (const auto& [text, invalid] : cases) {
        auto input = Json::parse(resource, text);
        check(input.has_value(), "Integer JSON fixtures must parse successfully");
        std::optional<EntityRuntimeState> state;
        auto result = session.decode(descriptor, *input, false, state);
        check(result.is_err() == invalid, "JSON validates modeled Integer width before hydration");
        if (invalid) {
            check(result.error().entity == "TypedCarrier" &&
                      result.error().message ==
                          "JSON_ENTITY_INPUT: invalid field type: scalar_value",
                  "JSON type diagnostics identify the canonical field without its private value");
        } else {
            const auto* scalar = result.value().get("scalar_value");
            check(scalar && (scalar->is_null() || scalar->try_i32()),
                  "JSON retains null and exact Integer carriers");
        }
        check(!state, "Scalar JSON input must not invent a loaded relationship graph");
    }
    auto omitted = Json::parse(resource, "{}");
    std::optional<EntityRuntimeState> state;
    auto result = session.decode(descriptor, *omitted, false, state);
    check(result && !result.value().get("scalar_value"),
          "Omitted Integer fields remain unselected rather than becoming zero");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        if (argc != 2) {
            throw std::invalid_argument("Specify one scalar-admission contract");
        }
        const auto contract = std::string_view(argv[1]);
        if (contract == "exact_integers") {
            exact_integers();
        } else if (contract == "integer_metadata") {
            integer_metadata();
        } else if (contract == "checker") {
            scalar_matrix(checker_case);
        } else if (contract == "final_plan") {
            scalar_matrix(final_plan_case);
            for (auto type : {DataType::Bool, DataType::I64, DataType::U64, DataType::F64}) {
                GlobalContext global;
                auto user_context = global.make_user_context();
                final_plan_case(*user_context,
                                type,
                                Value(user_context->memory_resource(), TypedNull{type}),
                                false,
                                false);
            }
        } else if (contract == "fix_order") {
            fix_order();
        } else if (contract == "create_payload") {
            scalar_matrix(create_payload_case);
        } else if (contract == "integer_json") {
            integer_json();
        } else {
            throw std::invalid_argument("Unknown scalar-admission contract");
        }
        std::cout << "Rust 8.2.0 scalar-admission contract passed: " << contract << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
