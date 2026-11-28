#include "indexed_mutation_values_observer_std.hpp"
#include "shared_descriptors_mixed_fixture.hpp"
import teaql_runtime;

int main() {
    teaql::GlobalContext global;
    auto user_context = global.make_user_context();
    auto memory = user_context->memory_resource();
    auto original = header_shared_descriptor(memory);
    teaql::EntityDescriptor copy(std::allocator_arg, teaql::Allocator(memory), original);
    if (&copy.read() != &original.read() ||
        copy.property_by_name("name") != original.property_by_name("name")) {
        throw std::runtime_error(
            "Header-created metadata did not share across the module boundary");
    }
    copy.table("module_table");
    if (!header_shared_descriptor_verify(copy, original)) {
        throw std::runtime_error("Module metadata mutation failed to isolate the header snapshot");
    }
    auto& retained = global.make<teaql::EntityDescriptor>(copy);
    user_context.reset();
    bool expired = false;
    try {
        (void)original.read();
    } catch (const teaql::ReferenceError&) {
        expired = true;
    }
    if (!expired || retained.read().table_name != "module_table") {
        throw std::runtime_error("Mixed metadata handles violated explicit Context lifetime");
    }
    std::cout << "Mixed header/module descriptor sharing, detachment and retention passed\n";
}
