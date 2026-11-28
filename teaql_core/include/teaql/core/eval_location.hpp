#pragma once
#include <teaql/core/object_location.hpp>
#include <teaql/memory/reference.hpp>

namespace teaql {
// Canonical identity and native calls remain separate. Only program-lifetime
// literals are borrowed; the segment storage belongs to the explicit scope.
class ExpressionPath {
public:
    using allocator_type = Allocator;

    ExpressionPath(std::allocator_arg_t, Allocator a) : segments_(a.resource()) {}

    ExpressionPath(std::allocator_arg_t, Allocator, const ExpressionPath&);

    ExpressionPath(std::allocator_arg_t, Allocator a, ExpressionPath&& other)
        : ExpressionPath(detail::move_to(a.resource(), std::move(other))) {}

    ExpressionPath(const ExpressionPath&) = delete;
    ExpressionPath(ExpressionPath&&) noexcept = default;

    ExpressionPath& operator=(ExpressionPath&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    static ExpressionPath root(Memory, StaticString);
    ExpressionPath member(StaticString) const;
    ExpressionPath member_as(StaticString name, StaticString method) const;
    ExpressionPath element(std::size_t) const;
    ExpressionPath first() const;
    ExpressionPath operation(StaticString call) const;
    ObjectLocation location(Memory) const;
    ObjectLocation failure_location(Memory) const;
    void mark_missing() noexcept;
    std::optional<std::string_view> missing_member() const noexcept;
    String render(Memory, bool broken) const;

    Memory memory_resource() const noexcept {
        return segments_.get_allocator().resource();
    }

private:
    enum class Kind { Property, Index, Operation };

    struct Segment {
        Kind kind;
        StaticString name = "";
        std::optional<StaticString> method;
        std::size_t index = 0;
        bool first = false;
    };

    Vector<Segment> segments_;
    std::optional<std::size_t> missing_;
    std::optional<StaticString> root_;
    ObjectLocation location_through(Memory, std::size_t count) const;
};

struct PreloadGuidance {
    using allocator_type = Allocator;
    StaticString action = "preload";
    Vector<WireLocationSegment> location;

    PreloadGuidance(std::allocator_arg_t, Allocator a) : location(a.resource()) {}

    PreloadGuidance(std::allocator_arg_t, Allocator, const PreloadGuidance&);

    PreloadGuidance(std::allocator_arg_t, Allocator a, PreloadGuidance&& other)
        : PreloadGuidance(detail::move_to(a.resource(), std::move(other))) {}

    PreloadGuidance(const PreloadGuidance&) = delete;
    PreloadGuidance(PreloadGuidance&&) noexcept = default;

    PreloadGuidance& operator=(PreloadGuidance&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const noexcept {
        return location.get_allocator().resource();
    }

    Json to_json(Memory) const;
};

struct WireNotLoadedDiagnostic {
    using allocator_type = Allocator;
    StaticString code = "NOT_LOADED";
    Vector<WireLocationSegment> location;
    String instance_path;
    String break_point;
    Vector<WireLocationSegment> attempted_location;
    String attempted_instance_path;
    std::size_t break_point_index = 0;
    std::optional<String> original_expression;
    std::optional<String> expression_with_broken_point;
    PreloadGuidance suggested_fix;
    WireNotLoadedDiagnostic(std::allocator_arg_t, Allocator);
    WireNotLoadedDiagnostic(std::allocator_arg_t, Allocator, const WireNotLoadedDiagnostic&);

    WireNotLoadedDiagnostic(std::allocator_arg_t, Allocator a, WireNotLoadedDiagnostic&& other)
        : WireNotLoadedDiagnostic(detail::move_to(a.resource(), std::move(other))) {}

    WireNotLoadedDiagnostic(const WireNotLoadedDiagnostic&) = delete;
    WireNotLoadedDiagnostic(WireNotLoadedDiagnostic&&) noexcept = default;

    WireNotLoadedDiagnostic& operator=(WireNotLoadedDiagnostic&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const noexcept {
        return location.get_allocator().resource();
    }

    Json to_json(Memory) const;
};

class NotLoadedDiagnostic {
public:
    using allocator_type = Allocator;
    ObjectLocation location;
    String break_point;
    NotLoadedDiagnostic(std::allocator_arg_t, Allocator, const ObjectLocation&, std::string_view);
    NotLoadedDiagnostic(std::allocator_arg_t, Allocator, const NotLoadedDiagnostic&);

    NotLoadedDiagnostic(std::allocator_arg_t, Allocator a, NotLoadedDiagnostic&& other)
        : NotLoadedDiagnostic(detail::move_to(a.resource(), std::move(other))) {}

    NotLoadedDiagnostic(const NotLoadedDiagnostic&) = delete;
    NotLoadedDiagnostic(NotLoadedDiagnostic&&) noexcept = default;

    NotLoadedDiagnostic& operator=(NotLoadedDiagnostic&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    static NotLoadedDiagnostic from_path(Memory,
                                         const ExpressionPath&,
                                         std::string_view fallback_member,
                                         StaticString terminal);

    NotLoadedDiagnostic& with_profile(JsonFieldNamingProfile profile) & {
        profile_ = profile;
        return *this;
    }

    NotLoadedDiagnostic&& with_profile(JsonFieldNamingProfile profile) && {
        profile_ = profile;
        return std::move(*this);
    }

    WireNotLoadedDiagnostic to_wire(Memory r) const {
        return to_wire_with(r, profile_);
    }

    WireNotLoadedDiagnostic to_wire_with(Memory, JsonFieldNamingProfile) const;
    String to_string(Memory) const;

    Memory memory_resource() const noexcept {
        return location.memory_resource();
    }

private:
    JsonFieldNamingProfile profile_ = JsonFieldNamingProfile::CamelCase;
    ObjectLocation attempted_location_;
    std::optional<String> original_expression_;
    std::optional<String> expression_with_broken_point_;
};
}
