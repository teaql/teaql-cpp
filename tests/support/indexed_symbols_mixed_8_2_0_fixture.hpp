#pragma once

namespace symbol_mixed {
struct Generation;
struct Definition;
inline constexpr auto& model = teaql::ModelSymbols::literal<Generation, "School">();
inline constexpr auto& expected = teaql::EntitySymbols::
    literal<Definition, model, teaql::EntityTypeId{0}, teaql::SymbolNames<"id", "name">>();

const teaql::EntitySymbols* from_header();
}
