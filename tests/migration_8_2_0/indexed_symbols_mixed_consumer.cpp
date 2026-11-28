#include <cstdio>
#include <memory_resource>
#include <optional>
#include <string_view>
import teaql_core;
#include "indexed_symbols_mixed_8_2_0_fixture.hpp"

int main() {
    const auto* header = symbol_mixed::from_header();
    const auto& imported = symbol_mixed::expected;
    auto valid = imported.validate(std::pmr::null_memory_resource());
    bool okay = header == &imported && header->same_layout(imported) &&
                &header->model() == &symbol_mixed::model && valid.is_ok() &&
                header->field(teaql::FieldSlot{1}) == "name";
    std::printf("Header/module dictionary identity: %s\n", okay ? "shared" : "different");
    return okay ? 0 : 1;
}
