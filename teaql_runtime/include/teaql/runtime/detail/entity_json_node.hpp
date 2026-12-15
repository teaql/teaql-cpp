#pragma once
#include <teaql/runtime/detail/entity_json.hpp>

namespace teaql::entity_json::detail {
// Ordered member pairs retain duplicate keys and source-order error precedence.
struct Node {
    using allocator_type = Allocator;
    using Array = Vector<Node>;
    using Object = Vector<std::pair<String, Node>>;
    using Storage = std::
        variant<std::monostate, bool, std::int64_t, std::uint64_t, double, String, Array, Object>;
    Storage data;

    explicit Node(Memory r) : resource_(r) {}

    Node(Memory r, bool value) : data(value), resource_(r) {}

    Node(Memory r, std::int64_t value) : data(value), resource_(r) {}

    Node(Memory r, std::uint64_t value) : data(value), resource_(r) {}

    Node(Memory r, double value) : data(value), resource_(r) {}

    Node(Memory r, const Node& value) : Node(r) {
        std::visit(
            [&](const auto& item) {
                using T = std::decay_t<decltype(item)>;
                if constexpr (std::same_as<T, String> || std::same_as<T, Array> ||
                              std::same_as<T, Object>) {
                    data.emplace<T>(item, r);
                }
                if constexpr (!(std::same_as<T, String> || std::same_as<T, Array> ||
                                std::same_as<T, Object>)) {
                    data = item;
                }
            },
            value.data);
    }

    Node(Memory r, Node&& value) : Node(r) {
        if (r == value.resource_) {
            data = std::move(value.data);
            return;
        }
        Node copy(r, std::as_const(value));
        data = std::move(copy.data);
    }

    template <class... Args>
    Node(std::allocator_arg_t, Allocator a, Args&&... args)
        : Node(a.resource(), std::forward<Args>(args)...) {}

    Node(const Node&) = delete;
    Node(Node&&) noexcept = default;

    Node& operator=(Node&& value) {
        return teaql::detail::assign_scoped(*this, std::move(value));
    }

    Memory memory_resource() const {
        return resource_;
    }

private:
    Memory resource_;
};

Node parse(Memory, std::string_view, Limits);
Json into_json(const Node&, const ObjectLocation&, std::string_view path);
std::optional<std::uint64_t> read_id(const Node&);
Value read_scalar(const Field&, const Node&, const ObjectLocation&, std::string_view path);
Json write_scalar(const Field&, const Value&, const ObjectLocation&, std::string_view path);
Json read_entity(const Model&,
                 std::string_view entity,
                 const Node&,
                 JsonFieldNamingProfile,
                 const ObjectLocation&,
                 std::string_view path);
Json write_entity(const Model&,
                  std::string_view entity,
                  const Record&,
                  JsonFieldNamingProfile,
                  const ObjectLocation&,
                  std::string_view path,
                  std::size_t depth,
                  std::size_t& budget);
}
