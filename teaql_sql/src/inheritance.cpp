#include <teaql/sql/detail/inheritance.hpp>
#include <algorithm>
#include <charconv>

namespace teaql {
namespace {
[[noreturn]] void invalid(Memory memory, std::string_view message) {
    String full("joined inheritance: ", memory);
    full.append(message);
    throw SqlCompileError(std::allocator_arg,
                          Allocator(memory),
                          SqlCompileError::Code::InvalidFunctionArguments,
                          full);
}

bool ascii_equal(std::string_view left, std::string_view right) {
    return left.size() == right.size() &&
           std::equal(
               left.begin(), left.end(), right.begin(), [](unsigned char a, unsigned char b) {
                   const auto lower = [](unsigned char c) {
                       return c >= 'A' && c <= 'Z' ? c + 32 : c;
                   };
                   return lower(a) == lower(b);
               });
}

String literal(Memory memory, std::string_view value) {
    String result("'", memory);
    for (const auto c : value) {
        result.push_back(c);
        if (c == '\'') {
            result.push_back(c);
        }
    }
    result.push_back('\'');
    return result;
}
}

namespace detail {
Vector<const EntityDescriptor*> inheritance_hierarchy(Memory memory,
                                                      const EntityDescriptor& entity) {
    Vector<const EntityDescriptor*> chain(memory);
    const auto* current = &entity;
    for (;;) {
        if (chain.size() >= 64 || std::ranges::any_of(chain, [&](const EntityDescriptor* node) {
                return node->name == current->name || node->table_name == current->table_name;
            })) {
            invalid(memory, "cyclic, repeated or excessively deep inheritance");
        }
        chain.push_back(current);
        const auto* parent = current->joined_parent.get();
        if (!parent) {
            break;
        }
        const auto route = [](const EntityDescriptor& descriptor) -> std::string_view {
            return descriptor.data_service ? std::string_view(*descriptor.data_service) : "default";
        };
        if (route(*current) != route(*parent)) {
            invalid(memory, "joined inheritance cannot cross data services");
        }
        for (const auto& property : parent->properties) {
            const auto* inherited = current->property_by_name(property.name);
            if (!inherited || *inherited != property) {
                String message("incompatible inherited field ", memory);
                message.append(current->name).append(".").append(property.name);
                invalid(memory, message);
            }
        }
        current = parent;
    }
    std::ranges::reverse(chain);
    if (chain.size() > 1) {
        if (!chain.front()->id_property() || !chain.front()->version_property()) {
            invalid(memory, "joined root requires identity and optimistic version");
        }
        for (const auto* node : chain) {
            for (std::size_t index = 0; index < node->properties.size(); ++index) {
                for (std::size_t previous = 0; previous < index; ++previous) {
                    if (node->properties[index].column_name ==
                        node->properties[previous].column_name) {
                        invalid(memory, "inherited SQL field mappings must be unambiguous");
                    }
                }
            }
        }
    }
    return chain;
}

std::optional<String>
runtime_type_projection(Memory memory, const SqlDialect& dialect, const EntityDescriptor& entity) {
    if (entity.inheritance_children.empty()) {
        return {};
    }
    const auto* id = entity.id_property();
    if (!id) {
        invalid(memory, "subtype view requires identity");
    }
    const auto q = [&](std::string_view name) {
        return dialect.quote_ident(memory, name);
    };
    const std::string_view outer =
        entity.joined_parent ? "__teaql_inherited" : std::string_view(entity.table_name);
    Vector<String> predicates(memory);
    for (std::size_t index = 0; index < entity.inheritance_children.size(); ++index) {
        const auto& child = entity.inheritance_children[index];
        bool repeated = false;
        for (std::size_t previous = 0; previous < index; ++previous) {
            const auto& other = entity.inheritance_children[previous];
            repeated |= child.name == other.name || child.table_name == other.table_name;
        }
        if (child.name.empty() || child.table_name.empty() || child.id_column.empty() ||
            child.name == entity.name || child.table_name == entity.table_name || repeated) {
            invalid(memory, "invalid or repeated direct-subtype storage hint");
        }
        String predicate("EXISTS (SELECT 1 FROM ", memory);
        predicate.append(q(child.table_name))
            .append(" AS ")
            .append(q("__teaql_subtype"))
            .append(" WHERE ")
            .append(q("__teaql_subtype"))
            .append(".")
            .append(q(child.id_column))
            .append(" = ")
            .append(q(outer))
            .append(".")
            .append(q(id->column_name))
            .append(")");
        predicates.push_back(std::move(predicate));
    }
    String branch("CASE ", memory);
    if (predicates.size() > 1) {
        branch.append("WHEN (");
        for (std::size_t index = 0; index < predicates.size(); ++index) {
            if (index) {
                branch.append(" + ");
            }
            branch.append("CASE WHEN ").append(predicates[index]).append(" THEN 1 ELSE 0 END");
        }
        branch.append(") > 1 THEN '__teaql_ambiguous_subtype__' ");
    }
    for (std::size_t index = 0; index < predicates.size(); ++index) {
        branch.append("WHEN ")
            .append(predicates[index])
            .append(" THEN ")
            .append(literal(memory, entity.inheritance_children[index].name))
            .append(" ");
    }
    branch.append("ELSE ")
        .append(literal(memory, entity.name))
        .append(" END AS ")
        .append(dialect.quote_result_alias(memory, "_type_"));
    return branch;
}

String
inheritance_source(Memory memory, const SqlDialect& dialect, const EntityDescriptor& entity) {
    if (!entity.joined_parent) {
        return dialect.quote_ident(memory, entity.table_name);
    }
    const auto chain = inheritance_hierarchy(memory, entity);
    const auto q = [&](std::string_view name) {
        return dialect.quote_ident(memory, name);
    };
    const auto alias = [&](std::size_t index) {
        char digits[24];
        const auto end = std::to_chars(digits, digits + sizeof(digits), index).ptr;
        String name("__teaql_inherit_", memory);
        name.append(digits, end);
        return q(name);
    };
    const auto* root_id = chain.front()->id_property();
    String from(q(chain.front()->table_name), memory);
    from.append(" AS ").append(alias(0));
    for (std::size_t index = 1; index < chain.size(); ++index) {
        from.append(" JOIN ")
            .append(q(chain[index]->table_name))
            .append(" AS ")
            .append(alias(index))
            .append(" ON ")
            .append(alias(index))
            .append(".")
            .append(q(chain[index]->id_property()->column_name))
            .append(" = ")
            .append(alias(0))
            .append(".")
            .append(q(root_id->column_name));
    }
    String projection(memory);
    for (const auto& property : entity.properties) {
        const auto declaring = std::ranges::find_if(chain, [&](const EntityDescriptor* node) {
            return node->property_by_name(property.name) != nullptr;
        });
        if (!projection.empty()) {
            projection.append(", ");
        }
        projection.append(alias(std::size_t(declaring - chain.begin())))
            .append(".")
            .append(q(property.column_name))
            .append(" AS ")
            .append(q(property.column_name));
    }
    String result("(SELECT ", memory);
    result.append(projection)
        .append(" FROM ")
        .append(from)
        .append(") AS ")
        .append(q("__teaql_inherited"));
    return result;
}
}

Vector<EntityDescriptor>
physical_entity_descriptors(Memory memory, std::span<const EntityDescriptor* const> entities) {
    Vector<EntityDescriptor> result(memory);
    for (const auto* entity : entities) {
        for (const auto* node : detail::inheritance_hierarchy(memory, *entity)) {
            auto physical = node->storage_descriptor(memory);
            if (node->joined_parent) {
                physical.relation("__teaql_inheritance_parent", node->joined_parent->name)
                    .local(node->id_property()->name)
                    .foreign(node->joined_parent->id_property()->name);
            }
            const auto previous =
                std::ranges::find_if(result, [&](const EntityDescriptor& candidate) {
                    return candidate.name == physical.name;
                });
            if (previous != result.end()) {
                if (*previous != physical) {
                    invalid(memory, "conflicting descriptors for one inheritance table");
                }
                continue;
            }
            result.push_back(std::move(physical));
        }
    }
    return result;
}

void validate_inherited_storage_columns(Memory memory,
                                        const EntityDescriptor& entity,
                                        std::span<const std::string_view> columns) {
    if (!entity.joined_parent) {
        return;
    }
    for (const auto column : columns) {
        for (const auto& property : entity.joined_parent->properties) {
            if (!property.is_id && ascii_equal(property.column_name, column)) {
                String message(entity.name, memory);
                message.append(" table ")
                    .append(entity.table_name)
                    .append(" contains inherited column ")
                    .append(column)
                    .append(
                        "; migrate flattened inherited storage explicitly before ensure_schema; no data was rewritten");
                invalid(memory, message);
            }
        }
    }
}
}
