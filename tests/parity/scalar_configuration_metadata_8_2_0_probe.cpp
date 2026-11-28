#include <cpp_scalar_configuration_8_2_0.hpp>
#include "../support/generated_metadata_8_2_0_observer.hpp"
#include <iostream>

using namespace teaql;
using namespace cpp_scalar_configuration_8_2_0;

int main() {
    auto* previous = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        GlobalContext global;
        {
            auto user_context = global.make_user_context();
            module(*user_context).apply_to(*user_context);
            generated_metadata_8_2_0::Observation observation(user_context->memory_resource());
            observation.add<Tenant, generated_detail::ModelFields<Tenant>>(
                *user_context, "tenant", "Tenant");
            observation.add<ScalarProbe, generated_detail::ModelFields<ScalarProbe>>(
                *user_context, "scalar_probe", "ScalarProbe");
            auto result = observation.finish();
            std::cout << result.dump(user_context->memory_resource()) << '\n';
        }
        if (global.live_user_bytes() != 0) {
            throw std::runtime_error("Scalar metadata retained User Context memory");
        }
    } catch (...) {
        std::pmr::set_default_resource(previous);
        throw;
    }
    std::pmr::set_default_resource(previous);
}
