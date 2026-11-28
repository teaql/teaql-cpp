#include <teaql/core/entity.hpp>
#include <teaql/runtime/context.hpp>
#include <array>
#include <iostream>

using namespace teaql;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void legacy(Memory resource) {
    EntityJsonTraversal traversal(std::allocator_arg, Allocator(resource));
    check(!traversal.is_strict_wire() && !traversal.failure(),
          "Ordinary presentation keeps legacy traversal behavior");
    check(traversal.enter("Node", 1) && !traversal.enter("Node", 1) && !traversal.failure(),
          "A legacy cycle stops expansion without reporting a strict-wire failure");
    traversal.leave();
    traversal.leave();
    for (std::uintptr_t index = 0; index < 129; ++index) {
        check(traversal.enter("Deep", index) == (index < 128),
              "Legacy traversal retains its hard expansion limit");
    }
    for (int index = 0; index < 129; ++index) {
        traversal.leave();
    }
    traversal.leave();
    check(traversal.enter("Node", 1) && !traversal.failure(),
          "Balanced leaves permit the same entity on an independent path");
    traversal.leave();
}

void identity(Memory resource) {
    auto traversal = EntityJsonTraversal::for_strict_wire(resource, 10, 10);
    check(traversal.is_strict_wire() && traversal.enter("ParentView", 7) &&
              traversal.enter("ChildView", 7),
          "Cycle identity includes both the declaring entity and object address");
    check(!traversal.enter("ParentView", 7) &&
              traversal.failure() == EntityJsonTraversalError::Cycle,
          "An active repeated typed object reports Cycle");
    traversal.leave();
    traversal.leave();
    traversal.leave();
    check(!traversal.enter("Unrelated", 9) &&
              traversal.failure() == EntityJsonTraversalError::Cycle,
          "Leaving a failed path does not silently clear the serialization failure");
    traversal.leave();
}

void depth(Memory resource) {
    auto traversal = EntityJsonTraversal::for_strict_wire(resource, 1, 100);
    check(traversal.enter("Root", 1) && !traversal.enter("Child", 2) &&
              traversal.failure() == EntityJsonTraversalError::Limit,
          "Strict depth counts the active path before entering its next object");
    traversal.leave();
    traversal.leave();
    auto zero_depth = EntityJsonTraversal::for_strict_wire(resource, 0, 100);
    check(!zero_depth.enter("Root", 1) && zero_depth.failure() == EntityJsonTraversalError::Limit,
          "The low-level guard immediately exhausts a zero-depth budget");
    zero_depth.leave();
}

void nodes(Memory resource) {
    auto traversal = EntityJsonTraversal::for_strict_wire(resource, 10, 2);
    for (std::uintptr_t index = 0; index < 2; ++index) {
        check(traversal.enter("Sibling", index), "Nodes at the exact budget remain expandable");
        traversal.leave();
    }
    check(!traversal.enter("Sibling", 2) && traversal.failure() == EntityJsonTraversalError::Limit,
          "Node accounting survives leaves and bounds the complete serialization");
    traversal.leave();
    auto both = EntityJsonTraversal::for_strict_wire(resource, 10, 1);
    check(both.enter("Root", 1) && !both.enter("Root", 1) &&
              both.failure() == EntityJsonTraversalError::Limit,
          "Budget exhaustion takes precedence over a simultaneous cycle");
    both.leave();
    both.leave();
}

void collision(Memory resource) {
    auto traversal = EntityJsonTraversal::for_strict_wire(resource, 1, 100);
    traversal.reject_dynamic_property_collision();
    check(traversal.failure() == EntityJsonTraversalError::DynamicPropertyCollision &&
              !traversal.enter("Root", 1),
          "A dynamic alias collision prevents partial wire serialization");
    check(!traversal.enter("Child", 2) && traversal.failure() == EntityJsonTraversalError::Limit,
          "Subsequent traversal preserves the original source's limit precedence");
    traversal.leave();
    traversal.leave();
    EntityJsonTraversal legacy_traversal(std::allocator_arg, Allocator(resource));
    legacy_traversal.reject_dynamic_property_collision();
    check(!legacy_traversal.enter("Root", 1) &&
              legacy_traversal.failure() == EntityJsonTraversalError::DynamicPropertyCollision,
          "An explicitly recorded failure also blocks ordinary traversal");
    legacy_traversal.leave();
}

void ownership(GlobalContext& global) {
    auto user_context = global.make_user_context();
    const auto resource = user_context->memory_resource();
    {
        auto traversal = EntityJsonTraversal::for_strict_wire(resource, 64, 100);
        std::array<char, 2048> name;
        name.fill('x');
        for (std::uintptr_t index = 0; index < 64; ++index) {
            check(traversal.enter(std::string_view(name.data(), name.size()), index),
                  "Long typed paths expand within the configured limits");
        }
        check(traversal.memory_resource() == resource && global.live_user_bytes() > 65536,
              "Path entries and long names allocate in the explicit User domain");
        for (int index = 0; index < 64; ++index) {
            traversal.leave();
        }
    }
    user_context->close();
    user_context->close();
    check(global.live_user_bytes() == 0,
          "Closing UserContext returns all traversal-name and path blocks");
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        if (argc != 2) {
            throw std::invalid_argument("Specify one strict JSON traversal contract");
        }
        GlobalContext global;
        const auto contract = std::string_view(argv[1]);
        if (contract == "ownership") {
            ownership(global);
        } else {
            auto user_context = global.make_user_context();
            const auto resource = user_context->memory_resource();
            if (contract == "legacy") {
                legacy(resource);
            } else if (contract == "identity") {
                identity(resource);
            } else if (contract == "depth") {
                depth(resource);
            } else if (contract == "nodes") {
                nodes(resource);
            } else if (contract == "collision") {
                collision(resource);
            } else {
                throw std::invalid_argument("Unknown strict JSON traversal contract");
            }
        }
        std::cout << "Rust 8.2.0 JSON traversal contract passed: " << contract << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
