#include <cpp_checker.hpp>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <iostream>

using namespace teaql;
using namespace cpp_checker;

namespace {
const Json& field(const Json& object, std::string_view key) {
    return std::get<Json::Object>(object.data).find(key)->second;
}

std::string_view text(const Json& object, std::string_view key) {
    return std::get<String>(field(object, key).data);
}

bool flag(const Json& object, std::string_view key) {
    const auto* value = std::get_if<bool>(&field(object, key).data);
    return value && *value;
}

class Logic final : public ProbeCheckerLogic {
public:
    Logic(std::allocator_arg_t,
          Allocator a,
          Vector<String>& trace,
          std::string_view action,
          bool custom)
        : ProbeCheckerLogic(std::allocator_arg, a), trace_(trace), action_(action, a.resource()),
          custom_(custom) {}

    std::span<const std::string_view> customContextFields() const override {
        static constexpr std::array<std::string_view, 1> names{"custom_note"};
        return custom_ ? std::span<const std::string_view>(names)
                       : std::span<const std::string_view>{};
    }

    void fixProbe(const UserContext&,
                  Probe& entity,
                  CheckObjectStatus,
                  const ObjectLocation&,
                  CheckResults&) const override {
        trace_.emplace_back("fix");
        entity.updateName("good").updateScore(3);
    }

    void checkAndFixProbe(const UserContext&,
                          Probe& entity,
                          CheckObjectStatus,
                          const ObjectLocation&,
                          CheckResults&) const override {
        trace_.emplace_back("legacy_unused");
        if (action_ == "repair") {
            entity.updateName("good").updateScore(3);
        }
        if (action_ == "invalidate") {
            entity.updateScore(99);
        }
    }

    void checkProbe(const UserContext&,
                    const Probe& entity,
                    CheckObjectStatus,
                    const ObjectLocation&,
                    CheckResults&) const override {
        String entry("check:", memory_resource());
        entry += entity.name();
        entry += ':';
        std::array<char, 32> buffer{};
        auto converted =
            std::to_chars(buffer.data(), buffer.data() + buffer.size(), entity.score());
        entry.append(buffer.data(), converted.ptr);
        trace_.emplace_back(std::move(entry));
    }

private:
    Vector<String>& trace_;
    String action_;
    bool custom_;
};

class Resolver final : public ContextFixResolver {
public:
    using allocator_type = Allocator;

    Resolver(std::allocator_arg_t, Allocator a, Vector<String>& trace, std::string_view mode)
        : trace_(trace), mode_(mode, a.resource()) {}

    Memory memory_resource() const {
        return mode_.get_allocator().resource();
    }

    Result<Value, ContextFixError> resolve(const UserContext& user_context,
                                           const ContextFixInput& input) const override {
        auto r = user_context.memory_resource();
        String entry("resolve:", r);
        entry += input.entity;
        entry += ':';
        entry += input.field;
        entry += ':';
        entry += input.function;
        entry += ':';
        entry += check_object_status_name(input.status);
        entry += ':';
        bool first = true;
        for (const auto& argument : input.arguments) {
            if (!first) {
                entry += '|';
            }
            first = false;
            entry += argument;
        }
        trace_.emplace_back(std::move(entry));
        using Output = Result<Value, ContextFixError>;
        if (mode_ == "fail") {
            return Output::err(r, ContextFixError{});
        }
        if (mode_ == "wrong") {
            return Output::ok(r, Value(r, true));
        }
        if (input.function == "actorName") {
            return Output::ok(r,
                              Value(r,
                                    input.arguments.empty()
                                        ? std::string_view{}
                                        : std::string_view(input.arguments[0])));
        }
        if (input.function == "now") {
            return Output::ok(r, Value(r, std::int64_t(1234)));
        }
        if (input.function == "tenantFromContext") {
            return Output::ok(r, Value(r, std::uint64_t(1)));
        }
        return Output::err(r, ContextFixError{});
    }

private:
    Vector<String>& trace_;
    String mode_;
};

Record base(Memory r) {
    Record values(r);
    for (auto name : {"id", "tenant_id"}) {
        values.emplace(String(name, r),
                       Value(r, std::uint64_t(name == std::string_view("id") ? 7 : 1)));
    }
    values.emplace(String("version", r), Value(r, std::int64_t(1)));
    values.emplace(String("name", r), Value(r, "good"));
    values.emplace(String("score", r), Value(r, std::int64_t(3)));
    values.emplace(String("long_value", r), Value(r, std::int64_t(0)));
    values.emplace(String("ratio", r), Value(r, 1.5));
    values.emplace(String("weight", r), Value(r, 1.5));
    values.emplace(String("amount", r), Value(r, Decimal::ZERO));
    for (auto name : {"managed_note", "stamp"}) {
        values.emplace(String(name, r), Value(r, "old"));
    }
    values.emplace(String("custom_note", r), Value(r, "custom"));
    for (auto name : {"created_at", "updated_at"}) {
        values.emplace(String(name, r), Value(r, Timestamp(0)));
    }
    values.emplace(String("assigned_tenant_id", r), Value(r));
    return values;
}

Value value(Memory r, std::string_view name, const Json& input) {
    if (std::holds_alternative<std::monostate>(input.data)) {
        return Value(r);
    }
    if (const auto* v = std::get_if<bool>(&input.data)) {
        return Value(r, *v);
    }
    if (const auto* v = std::get_if<String>(&input.data)) {
        return name == "amount" ? Value(r, *Decimal::parse(*v)) : Value(r, *v);
    }
    if (name == "ratio" || name == "weight") {
        return std::visit(
            [&](const auto& v) -> Value {
                if constexpr (std::is_arithmetic_v<std::decay_t<decltype(v)>>) {
                    return Value(r, double(v));
                } else {
                    throw std::runtime_error("Expected a numeric fixture");
                }
            },
            input.data);
    }
    auto integer = std::get_if<std::int64_t>(&input.data);
    auto unsigned_integer = std::get_if<std::uint64_t>(&input.data);
    if (!integer && !unsigned_integer) {
        throw std::runtime_error("Expected an integer fixture");
    }
    if (name == "id" || name.ends_with("_id")) {
        return Value(r, unsigned_integer ? *unsigned_integer : std::uint64_t(*integer));
    }
    return Value(r, integer ? *integer : std::int64_t(*unsigned_integer));
}

FieldSet fields(Memory r, const Json::Array& names) {
    FieldSet result(r);
    for (const auto& name : names) {
        result.emplace(std::get<String>(name.data));
    }
    return result;
}

Value hints(Memory r, const Json::Array& names) {
    Value::List result(r);
    for (const auto& name : names) {
        result.emplace_back(std::get<String>(name.data));
    }
    return Value(r, result);
}

Json observe(Memory destination, GlobalContext& global, const Json& input) {
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    module(*user_context).apply_to(*user_context);
    user_context->with_active_root("Tenant", 1);
    auto& trace = user_context->make<Vector<String>>();
    auto& resolver = user_context->make<Resolver>(trace, text(input, "resolver"));
    user_context->set_context_fix_resolver(*user_context, resolver);
    Record row = flag(input, "sparse") ? Record(r) : base(r);
    for (const auto& [key, data] : std::get<Json::Object>(field(input, "values").data)) {
        row.insert_or_assign(String(key, r), value(r, key, data));
    }
    EntityValues values(std::allocator_arg, Allocator(r), row);
    auto status = text(input, "status") == "create"   ? CheckObjectStatus::Create
                  : text(input, "status") == "update" ? CheckObjectStatus::Update
                                                      : CheckObjectStatus::Unknown;
    const auto* dirty = std::get_if<Json::Array>(&field(input, "dirty").data);
    auto location = ObjectLocation::root(r).member("probe_list").element(2);
    CheckResults findings(r);
    auto& logic = user_context->make<Logic>(trace, text(input, "action"), flag(input, "custom"));
    auto& checker = user_context->make<ProbeChecker>(logic);
    auto mode = text(input, "mode");
    if (mode == "typed") {
        auto decoded =
            Probe::from_compact_row(r, CompactRow(std::allocator_arg, Allocator(r), row));
        if (!decoded) {
            throw std::runtime_error("Materialize the actual generated Probe");
        }
        auto& entity = decoded.value();
        if (dirty) {
            auto copy = detail::clone_in(r, entity);
            auto before = std::move(copy).into_values();
            entity.set_checker_dirty_fields(fields(r, *dirty), before);
        }
        checker.check_and_fix_typed(*user_context, entity, status, location, findings);
        values = EntityValues(std::allocator_arg, Allocator(r), std::move(entity).into_values());
    } else if (mode == "finalized") {
        checker.check_fixed_values(*user_context, values, location, findings);
    } else if (mode == "erased") {
        values.insert_named(check_object_status_field, check_object_status_value(r, status));
        if (dirty) {
            values.insert_named("_dirty_fields", hints(r, *dirty));
        }
        if (const auto* loaded = std::get_if<Json::Array>(&field(input, "loaded").data)) {
            values.insert_named("_loaded_fields", hints(r, *loaded));
        }
        auto& adapter =
            user_context->make<TypedEntityChecker<Probe, ProbeChecker>>(*user_context, checker);
        if (const auto* effective = std::get_if<bool>(&field(input, "effective").data)) {
            adapter.check_and_fix_for_mutation(
                *user_context, values, location, findings, *effective);
        } else {
            adapter.check_and_fix(*user_context, values, location, findings);
        }
    } else {
        throw std::runtime_error("Unknown Checker fixture mode");
    }
    auto out = detail::model_json(destination);
    detail::model_put(out, "id", text(input, "id"));
    auto named = detail::model_json(destination);
    for (const auto& [key, v] : values.named_entries()) {
        detail::model_put(named, key, v.to_json_value(destination));
    }
    detail::model_put(out, "values", named);
    Json::Array calls(destination), managed(destination), results(destination);
    for (const auto& entry : trace) {
        calls.emplace_back(entry);
    }
    for (auto name : checker.managed_context_fields()) {
        managed.emplace_back(name);
    }
    for (const auto& finding : findings) {
        results.emplace_back(
            finding.to_wire(destination, JsonFieldNamingProfile::CamelCase).to_json(destination));
    }
    detail::model_put(out, "trace", calls);
    detail::model_put(out, "managed", managed);
    detail::model_put(out, "findings", results);
    return out;
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    const auto* filename = std::getenv("TEAQL_GENERATED_CHECKER_CASES");
    if (!filename) {
        throw std::runtime_error("Set the complete Checker fixture input");
    }
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Open the complete Checker fixture input");
    }
    const std::string input((std::istreambuf_iterator<char>(file)),
                            std::istreambuf_iterator<char>());
    GlobalContext global;
    auto report_user_context = global.make_user_context();
    auto r = report_user_context->memory_resource();
    auto parsed = Json::parse(r, input);
    if (!parsed) {
        throw std::runtime_error("Parse the complete Checker fixture");
    }
    Json::Array cases(r);
    for (const auto& test : std::get<Json::Array>(field(*parsed, "cases").data)) {
        cases.emplace_back(observe(r, global, test));
    }
    auto out = detail::model_json(r);
    detail::model_put(out, "input", input);
    detail::model_put(out, "cases", cases);
    std::cout << out.dump(r) << '\n';
}
