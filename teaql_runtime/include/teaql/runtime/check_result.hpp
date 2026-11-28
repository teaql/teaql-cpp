#pragma once
#include <teaql/core/value.hpp>
#include <teaql/core/object_location.hpp>
#include <span>

namespace teaql {
class DebugWriter;
struct CheckResult;

namespace checker_messages::detail {
struct RenderedState;
class MessageEngine;
RenderedState* clone_rendered_state(Memory, const RenderedState*);
std::optional<std::size_t> rendered_original_length(const CheckResult&);
bool has_rendered_state(const CheckResult&);
}
enum class CheckRule {
    Required,
    InvalidType,
    Min,
    Max,
    MinStringLength,
    MaxStringLength,
    ContextRootMissing,
    ContextRootMismatch,
    InvalidDeletionState,
    InvalidVersionState,
    VersionExhausted
};
std::string_view wire_id(CheckRule);
std::string_view debug_name(CheckRule);

struct WireCheckResult {
    using allocator_type = Allocator;
    String rule_id;
    std::optional<String> entity_type;
    Vector<WireLocationSegment> location;
    String instance_path;
    std::optional<String> source_instance_path;
    std::optional<Json> input_value, system_value;
    std::optional<String> message;

    WireCheckResult(std::allocator_arg_t, Allocator a)
        : rule_id(a.resource()), location(a.resource()), instance_path(a.resource()) {}

    WireCheckResult(std::allocator_arg_t, Allocator, const WireCheckResult&);

    WireCheckResult(std::allocator_arg_t, Allocator a, WireCheckResult&& other)
        : WireCheckResult(detail::move_to(a.resource(), std::move(other))) {}

    WireCheckResult(const WireCheckResult&) = delete;
    WireCheckResult(WireCheckResult&&) noexcept = default;

    WireCheckResult& operator=(WireCheckResult&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const noexcept {
        return rule_id.get_allocator().resource();
    }

    Json to_json(Memory) const;
    bool operator==(const WireCheckResult&) const = default;
};

struct CheckResult {
    using allocator_type = Allocator;
    CheckRule rule;
    ObjectLocation location;
    std::optional<Value> input_value, system_value;
    std::optional<String> message, entity_type, source_instance_path;

    CheckResult(std::allocator_arg_t, Allocator a, CheckRule rule, const ObjectLocation& location)
        : rule(rule), location(std::allocator_arg, a, location) {}

    CheckResult(std::allocator_arg_t, Allocator a, CheckRule rule, ObjectLocation&& location)
        : rule(rule), location(std::allocator_arg, a, std::move(location)) {}

    CheckResult(std::allocator_arg_t, Allocator, const CheckResult&);

    CheckResult(std::allocator_arg_t, Allocator a, CheckResult&& other)
        : CheckResult(detail::move_to(a.resource(), std::move(other))) {}

    CheckResult(const CheckResult&) = delete;
    CheckResult(CheckResult&&) noexcept = default;

    CheckResult& operator=(CheckResult&& other) {
        return detail::assign_scoped(*this, std::move(other));
    }

    static CheckResult required(Memory r, ObjectLocation location) {
        return CheckResult(
            std::allocator_arg, Allocator(r), CheckRule::Required, std::move(location));
    }

    template <class B, class C>
    static CheckResult min(Memory r, ObjectLocation location, B&& bound, C&& current) {
        CheckResult out(std::allocator_arg, Allocator(r), CheckRule::Min, std::move(location));
        out.with_system_value(std::forward<B>(bound));
        out.with_input_value(std::forward<C>(current));
        return out;
    }

    template <class B, class C>
    static CheckResult max(Memory r, ObjectLocation location, B&& bound, C&& current) {
        CheckResult out(std::allocator_arg, Allocator(r), CheckRule::Max, std::move(location));
        out.with_system_value(std::forward<B>(bound));
        out.with_input_value(std::forward<C>(current));
        return out;
    }

    template <class C>
    static CheckResult
    min_str(Memory r, ObjectLocation location, std::uint64_t bound, C&& current) {
        CheckResult out(
            std::allocator_arg, Allocator(r), CheckRule::MinStringLength, std::move(location));
        out.with_system_value(bound);
        out.with_input_value(std::forward<C>(current));
        return out;
    }

    template <class C>
    static CheckResult
    max_str(Memory r, ObjectLocation location, std::uint64_t bound, C&& current) {
        CheckResult out(
            std::allocator_arg, Allocator(r), CheckRule::MaxStringLength, std::move(location));
        out.with_system_value(bound);
        out.with_input_value(std::forward<C>(current));
        return out;
    }

    template <class T>
    CheckResult& with_input_value(T&& value) & {
        input_value.emplace(memory_resource(), std::forward<T>(value));
        return *this;
    }

    template <class T>
    CheckResult&& with_input_value(T&& value) && {
        with_input_value(std::forward<T>(value));
        return std::move(*this);
    }

    template <class T>
    CheckResult& with_system_value(T&& value) & {
        system_value.emplace(memory_resource(), std::forward<T>(value));
        return *this;
    }

    template <class T>
    CheckResult&& with_system_value(T&& value) && {
        with_system_value(std::forward<T>(value));
        return std::move(*this);
    }

    CheckResult& with_message(std::string_view value) & {
        message.emplace(value, memory_resource());
        return *this;
    }

    CheckResult&& with_message(std::string_view value) && {
        with_message(value);
        return std::move(*this);
    }

    CheckResult& with_entity_type(std::string_view value) & {
        entity_type.emplace(value, memory_resource());
        return *this;
    }

    CheckResult&& with_entity_type(std::string_view value) && {
        with_entity_type(value);
        return std::move(*this);
    }

    CheckResult& with_source_instance_path(std::string_view value) & {
        source_instance_path.emplace(value, memory_resource());
        return *this;
    }

    CheckResult&& with_source_instance_path(std::string_view value) && {
        with_source_instance_path(value);
        return std::move(*this);
    }

    Memory memory_resource() const noexcept {
        return location.memory_resource();
    }

    String to_string(Memory) const;
    WireCheckResult to_wire(Memory, JsonFieldNamingProfile) const;

    bool operator==(const CheckResult& other) const {
        return rule == other.rule && location == other.location &&
               input_value == other.input_value && system_value == other.system_value &&
               message == other.message && entity_type == other.entity_type &&
               source_instance_path == other.source_instance_path;
    }

private:
    friend class checker_messages::detail::MessageEngine;
    friend std::optional<std::size_t>
    checker_messages::detail::rendered_original_length(const CheckResult&);
    friend bool checker_messages::detail::has_rendered_state(const CheckResult&);
    checker_messages::detail::RenderedState* presentation_ = nullptr;
};

using CheckResults = Vector<CheckResult>;
}
