#pragma once
#include <teaql/core/debug.hpp>
#include <teaql/core/symbol.hpp>

namespace teaql {
inline void write_debug(DebugWriter& writer, EntityTypeId value) {
    writer.tuple("EntityTypeId", [&](auto& out) {
        out.integer(value.value);
    });
}

inline void write_debug(DebugWriter& writer, FieldSlot value) {
    writer.tuple("FieldSlot", [&](auto& out) {
        out.integer(value.value);
    });
}

inline void write_debug(DebugWriter& writer, RelationSlot value) {
    writer.tuple("RelationSlot", [&](auto& out) {
        out.integer(value.value);
    });
}

inline void write_debug(DebugWriter& writer, const ModelSymbols& value) {
    writer.structure("ModelSymbols", [&](auto& fields) {
        fields.field("entities", [&](auto& out) {
            out.sequence(value.entities(), [](auto& inner, std::string_view name) {
                inner.text(name);
            });
        });
    });
}

inline void write_debug(DebugWriter& writer, const EntitySymbols& value) {
    writer.structure("EntitySymbols", [&](auto& fields) {
        fields.field("model", [&](auto& out) {
            write_debug(out, value.model());
        });
        fields.field("entity", [&](auto& out) {
            write_debug(out, value.entity());
        });
        fields.field("fields", [&](auto& out) {
            out.sequence(value.fields(), [](auto& inner, std::string_view name) {
                inner.text(name);
            });
        });
        fields.field("relations", [&](auto& out) {
            out.sequence(value.relations(), [](auto& inner, std::string_view name) {
                inner.text(name);
            });
        });
    });
}
}
