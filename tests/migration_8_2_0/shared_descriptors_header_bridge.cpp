#include <teaql/core.hpp>
#include "shared_descriptors_mixed_fixture.hpp"

teaql::EntityDescriptor header_shared_descriptor(std::pmr::memory_resource* memory) {
    teaql::EntityDescriptor value(std::allocator_arg, teaql::Allocator(memory), "School");
    value.table("header_table");
    teaql::PropertyDescriptor name(memory, "name", teaql::DataType::Text, "Legacy Name");
    value.property(name);
    return value;
}

bool header_shared_descriptor_verify(const teaql::EntityDescriptor& changed,
                                     const teaql::EntityDescriptor& original) {
    return changed.read().table_name == "module_table" &&
           original.read().table_name == "header_table" && &changed.read() != &original.read() &&
           changed.property_by_name("name")->column_name == "Legacy Name";
}
