#include <teaql/sql/detail/inherited_mutation.hpp>
#include <teaql/data_service/sql_log.hpp>
#include <algorithm>

namespace teaql::detail {
std::optional<std::int64_t> inherited_mutation_version(const MutationRequest& request) {
    return std::visit(
        [](const auto& command) -> std::optional<std::int64_t> {
            using T = std::decay_t<decltype(command)>;
            if constexpr (std::same_as<T, InsertCommand>) {
                return 1;
            }
            if constexpr (std::same_as<T, UpdateCommand> || std::same_as<T, DeleteCommand>) {
                return command.expected_version_value;
            }
            if constexpr (std::same_as<T, RecoverCommand>) {
                return command.expected_version;
            }
            throw std::logic_error("An inherited physical request cannot be a batch");
        },
        request.data);
}

Vector<InheritedMutationPart>
plan_inherited_mutation(Memory memory,
                        const EntityDescriptor& logical,
                        std::span<const EntityDescriptor* const> hierarchy,
                        const MutationRequest& request) {
    if (const auto* recover = std::get_if<RecoverCommand>(&request.data)) {
        for (const auto& [field, value] : recover->values.fields) {
            (void)value;
            const auto* property = logical.property_by_name(field);
            if (!property) {
                throw SqlCompileError(std::allocator_arg,
                                      Allocator(memory),
                                      SqlCompileError::Code::UnknownField,
                                      field);
            }
            if (property->is_id || property->is_version) {
                throw SqlCompileError(
                    std::allocator_arg,
                    Allocator(memory),
                    SqlCompileError::Code::InvalidFunctionArguments,
                    "recovery cannot change identity or supply its successor version");
            }
        }
    }
    const auto* deletion = std::get_if<DeleteCommand>(&request.data);
    const bool reverse = deletion && !deletion->soft_delete;
    Vector<InheritedMutationPart> parts(memory);
    parts.reserve(hierarchy.size());
    for (std::size_t offset = 0; offset < hierarchy.size(); ++offset) {
        const auto index = reverse ? hierarchy.size() - offset - 1 : offset;
        auto storage = hierarchy[index]->storage_descriptor(memory);
        storage.audit_mask_fields.clear();
        storage.audit_mask_fields_declared = true;
        for (const auto& property : storage.properties) {
            const auto policy = SqlIntentRedactions::field_policy(logical, property.name);
            if (policy == SqlParameterLogPolicy::Unknown) {
                storage.audit_mask_fields_declared = false;
                continue;
            }
            if (policy == SqlParameterLogPolicy::Masked ||
                policy == SqlParameterLogPolicy::Credential) {
                storage.audit_mask_fields.emplace_back(property.name);
            }
        }
        auto part = clone_in(memory, request);
        const auto retain_declared = [&](MutationValues& values) {
            std::erase_if(static_cast<Record&>(values.fields), [&](const auto& entry) {
                return !storage.property_by_name(entry.first);
            });
        };
        bool keep = true;
        std::optional<UpdateCommand> recovered_update;
        std::visit(
            [&](auto& command) {
                using T = std::decay_t<decltype(command)>;
                if constexpr (std::same_as<T, InsertCommand>) {
                    retain_declared(command.values);
                }
                if constexpr (std::same_as<T, UpdateCommand>) {
                    retain_declared(command.values);
                    if (index != 0) {
                        command.expected_version_value.reset();
                        // Ledger batches also carry the target ID. It is not
                        // an assignment and cannot justify an otherwise empty
                        // intermediate-table UPDATE.
                        keep = std::ranges::any_of(command.values.fields, [&](const auto& entry) {
                            const auto* property = storage.property_by_name(entry.first);
                            return property && !property->is_id;
                        });
                    }
                }
                if constexpr (std::same_as<T, DeleteCommand>) {
                    if (index != 0) {
                        keep = !command.soft_delete;
                        command.expected_version_value.reset();
                    }
                }
                if constexpr (std::same_as<T, RecoverCommand>) {
                    retain_declared(command.values);
                    if (index != 0) {
                        keep = !command.values.fields.empty();
                        if (keep) {
                            recovered_update.emplace(
                                std::allocator_arg, Allocator(memory), command.entity, command.id);
                            recovered_update->values.fields =
                                consume_record(memory, command.values.fields);
                            recovered_update->trace_chain = clone_in(memory, command.trace_chain);
                        }
                    }
                }
                if constexpr (!((std::same_as<T, InsertCommand>) ||
                                (std::same_as<T, UpdateCommand>) ||
                                (std::same_as<T, DeleteCommand>) ||
                                (std::same_as<T, RecoverCommand>))) {
                    throw std::logic_error(
                        "Expand batches before planning joined physical statements");
                }
            },
            part.data);
        if (recovered_update) {
            part.data.emplace<UpdateCommand>(std::move(*recovered_update));
        }
        if (keep) {
            parts.emplace_back(std::move(storage), std::move(part));
        }
    }
    return parts;
}

Expr inherited_write_guard(Memory memory,
                           const EntityDescriptor& logical,
                           const EntityDescriptor& root,
                           const Expr& guard,
                           std::int64_t expected_version) {
    const auto& id = root.require_id_property();
    const auto& version = root.require_version_property();
    SelectQuery population(std::allocator_arg, Allocator(memory), logical.name);
    population.project(id.name);
    population.filter(guard.and_expr(Expr::eq(memory, version.name, expected_version)));
    return Expr::in_subquery(memory, id.name, logical, population, id.name);
}
}
