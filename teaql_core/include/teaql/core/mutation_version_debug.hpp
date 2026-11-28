#pragma once
#include <teaql/core/debug.hpp>
#include <teaql/core/mutation_debug.hpp>
#include <teaql/core/mutation_version.hpp>

namespace teaql {
inline void write_debug(DebugWriter& writer, const MutationVersionError& error) {
    using Code = MutationVersionError::Code;
    if (error.code == Code::Exhausted) {
        writer.structure("Exhausted", [&](auto& fields) {
            fields.field("operation", [&](auto& out) {
                write_debug(out, error.operation);
            });
            fields.field("version", [&](auto& out) {
                out.integer(error.version());
            });
        });
        return;
    }
    constexpr std::string_view names[]{"InvalidUpdate", "InvalidDelete", "InvalidRecovery"};
    if (static_cast<unsigned>(error.code) >= std::size(names)) {
        throw std::invalid_argument("Unknown mutation version error diagnostic");
    }
    writer.tuple(names[static_cast<unsigned>(error.code)], [&](auto& out) {
        out.integer(error.version());
    });
}
}
