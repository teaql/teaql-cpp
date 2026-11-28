#include <map>
#include <memory_resource>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>
import teaql_runtime;

static_assert(std::is_same_v<teaql::ContextFixInput, teaql::runtime::ContextFixInput>);
static_assert(std::is_same_v<teaql::ContextFixDecoder<teaql::String>,
                             teaql::runtime::ContextFixDecoder<teaql::String>>);
static_assert(std::is_empty_v<teaql::ContextFixError>);

class ModuleResolver final : public teaql::runtime::ContextFixResolver {
public:
    using allocator_type = teaql::Allocator;

    ModuleResolver(std::allocator_arg_t, teaql::Allocator) {}

    teaql::Result<teaql::Value, teaql::ContextFixError>
    resolve(const teaql::UserContext& user_context,
            const teaql::ContextFixInput& input) const override {
        auto memory = user_context.memory_resource();
        using Output = teaql::Result<teaql::Value, teaql::ContextFixError>;
        if (input.entity != "Probe" || input.field != "name") {
            return Output::err(memory, teaql::ContextFixError{});
        }
        return Output::ok(memory, teaql::Value(memory, "module prepared value"));
    }
};

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    teaql::GlobalContext global;
    auto user_context = global.make_user_context();
    const auto memory = user_context->memory_resource();
    auto& clock =
        user_context->make<teaql::FixedBusinessClock>(*teaql::UtcDateTime::from_timestamp(17, 0));
    user_context->set_business_clock(*user_context, clock);
    teaql::CheckResults results(memory);
    auto now =
        user_context->context_fix_value<teaql::Timestamp>("Probe",
                                                          "created_at",
                                                          "now",
                                                          {},
                                                          teaql::CheckObjectStatus::Create,
                                                          teaql::ObjectLocation::root(memory),
                                                          results);
    if (!now || *now != teaql::Timestamp(17'000)) {
        return 1;
    }
    auto& resolver = global.make<ModuleResolver>();
    user_context->with_context_fix_resolver(global, resolver);
    auto value = user_context->context_fix_value<teaql::String>("Probe",
                                                                "name",
                                                                "prepared",
                                                                {},
                                                                teaql::CheckObjectStatus::Update,
                                                                teaql::ObjectLocation::root(memory),
                                                                results);
    return value && *value == "module prepared value" && results.empty() ? 0 : 1;
}
