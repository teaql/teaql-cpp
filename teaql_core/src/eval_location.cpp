#include <teaql/core/eval_location.hpp>
#include <teaql/core/detail/model_json.hpp>
#include <charconv>

namespace teaql {
namespace {
void wire_segments(const ObjectLocation& source, Vector<WireLocationSegment>& destination) {
    for (const auto& segment : source.segments()) {
        if (auto* name = std::get_if<String>(&segment.data)) {
            destination.emplace_back(std::string_view(*name));
            continue;
        }
        destination.emplace_back(std::get<std::size_t>(segment.data));
    }
}

Json segments_json(Memory r, const Vector<WireLocationSegment>& segments) {
    Json::Array values(r);
    values.reserve(segments.size());
    for (const auto& segment : segments) {
        values.emplace_back(segment.to_json(r));
    }
    return Json(r, values);
}

void optional_string(Json& out, std::string_view key, const std::optional<String>& value) {
    if (value) {
        detail::model_put(out, key, *value);
        return;
    }
    detail::model_put(out, key, Json(out.memory_resource()));
}
}

ExpressionPath::ExpressionPath(std::allocator_arg_t, Allocator a, const ExpressionPath& other)
    : segments_(other.segments_, a.resource()), missing_(other.missing_), root_(other.root_) {}

ExpressionPath ExpressionPath::root(Memory r, StaticString expression) {
    ExpressionPath result(std::allocator_arg, Allocator(r));
    result.root_ = expression;
    return result;
}

ExpressionPath ExpressionPath::member(StaticString name) const {
    auto next = detail::clone_in(memory_resource(), *this);
    next.segments_.push_back(Segment{Kind::Property, name, {}});
    return next;
}

ExpressionPath ExpressionPath::member_as(StaticString name, StaticString method) const {
    auto next = detail::clone_in(memory_resource(), *this);
    next.segments_.push_back(Segment{Kind::Property, name, method});
    return next;
}

ExpressionPath ExpressionPath::element(std::size_t index) const {
    auto next = detail::clone_in(memory_resource(), *this);
    next.segments_.push_back(Segment{Kind::Index, "", {}, index});
    return next;
}

ExpressionPath ExpressionPath::first() const {
    auto next = detail::clone_in(memory_resource(), *this);
    next.segments_.push_back(Segment{Kind::Index, "", {}, 0, true});
    return next;
}

ExpressionPath ExpressionPath::operation(StaticString call) const {
    auto next = detail::clone_in(memory_resource(), *this);
    next.segments_.push_back(Segment{Kind::Operation, call, {}});
    return next;
}

ObjectLocation ExpressionPath::location_through(Memory r, std::size_t count) const {
    auto result = ObjectLocation::root(r);
    for (std::size_t i = 0; i < count; ++i) {
        const auto& segment = segments_[i];
        if (segment.kind == Kind::Property) {
            result.member(segment.name.view());
            continue;
        }
        if (segment.kind == Kind::Index) {
            result.element(segment.index);
        }
    }
    return result;
}

ObjectLocation ExpressionPath::location(Memory r) const {
    return location_through(r, segments_.size());
}

ObjectLocation ExpressionPath::failure_location(Memory r) const {
    return location_through(r, missing_ ? *missing_ + 1 : segments_.size());
}

void ExpressionPath::mark_missing() noexcept {
    if (!missing_ && !segments_.empty()) {
        missing_ = segments_.size() - 1;
    }
}

std::optional<std::string_view> ExpressionPath::missing_member() const noexcept {
    if (missing_ && segments_[*missing_].kind == Kind::Property) {
        return segments_[*missing_].name.view();
    }
    return {};
}

String ExpressionPath::render(Memory r, bool broken) const {
    String result(root_ ? root_->view() : "E::entity(<root>)", r);
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        const auto& segment = segments_[i];
        const auto append_segment = [&]() {
            if (segment.kind == Kind::Property) {
                result += '.';
                const auto append_property = [&]() {
                    if (segment.method) {
                        result += segment.method->view();
                        return;
                    }
                    result += "get_";
                    result += segment.name.view();
                };
                append_property();
                result += "()";
                return;
            }
            if (segment.kind == Kind::Index) {
                const auto append_index = [&]() {
                    if (segment.first) {
                        result += ".first()";
                        return;
                    }
                    char digits[32];
                    auto end =
                        std::to_chars(std::begin(digits), std::end(digits), segment.index).ptr;
                    result += ".get(";
                    result.append(digits, end);
                    result += ')';
                };
                append_index();
                return;
            }
            result += '.';
            result += segment.name.view();
        };
        append_segment();
        if (broken && missing_ == i) {
            result += "<broken>";
        }
    }
    return result;
}

PreloadGuidance::PreloadGuidance(std::allocator_arg_t, Allocator a, const PreloadGuidance& other)
    : action(other.action), location(other.location, a.resource()) {}

Json PreloadGuidance::to_json(Memory r) const {
    auto result = detail::model_json(r);
    detail::model_put(result, "action", action.view());
    detail::model_put(result, "location", segments_json(r, location));
    return result;
}

WireNotLoadedDiagnostic::WireNotLoadedDiagnostic(std::allocator_arg_t, Allocator a)
    : location(a.resource()), instance_path(a.resource()), break_point(a.resource()),
      attempted_location(a.resource()), attempted_instance_path(a.resource()),
      suggested_fix(std::allocator_arg, a) {}

WireNotLoadedDiagnostic::WireNotLoadedDiagnostic(std::allocator_arg_t,
                                                 Allocator a,
                                                 const WireNotLoadedDiagnostic& other)
    : code(other.code), location(other.location, a.resource()),
      instance_path(other.instance_path, a.resource()),
      break_point(other.break_point, a.resource()),
      attempted_location(other.attempted_location, a.resource()),
      attempted_instance_path(other.attempted_instance_path, a.resource()),
      break_point_index(other.break_point_index),
      original_expression(detail::clone_in(a.resource(), other.original_expression)),
      expression_with_broken_point(
          detail::clone_in(a.resource(), other.expression_with_broken_point)),
      suggested_fix(std::allocator_arg, a, other.suggested_fix) {}

Json WireNotLoadedDiagnostic::to_json(Memory r) const {
    auto result = detail::model_json(r);
    detail::model_put(result, "code", code.view());
    detail::model_put(result, "location", segments_json(r, location));
    detail::model_put(result, "instancePath", instance_path);
    detail::model_put(result, "breakPoint", break_point);
    detail::model_put(result, "attemptedLocation", segments_json(r, attempted_location));
    detail::model_put(result, "attemptedInstancePath", attempted_instance_path);
    detail::model_put(result, "breakPointIndex", break_point_index);
    optional_string(result, "originalExpression", original_expression);
    optional_string(result, "expressionWithBrokenPoint", expression_with_broken_point);
    detail::model_put(result, "suggestedFix", suggested_fix.to_json(r));
    return result;
}

NotLoadedDiagnostic::NotLoadedDiagnostic(std::allocator_arg_t,
                                         Allocator a,
                                         const ObjectLocation& source,
                                         std::string_view member)
    : location(std::allocator_arg, a, source), break_point(member, a.resource()),
      attempted_location_(std::allocator_arg, a, source) {}

NotLoadedDiagnostic::NotLoadedDiagnostic(std::allocator_arg_t,
                                         Allocator a,
                                         const NotLoadedDiagnostic& other)
    : location(std::allocator_arg, a, other.location), break_point(other.break_point, a.resource()),
      profile_(other.profile_),
      attempted_location_(std::allocator_arg, a, other.attempted_location_),
      original_expression_(detail::clone_in(a.resource(), other.original_expression_)),
      expression_with_broken_point_(
          detail::clone_in(a.resource(), other.expression_with_broken_point_)) {}

NotLoadedDiagnostic NotLoadedDiagnostic::from_path(Memory r,
                                                   const ExpressionPath& path,
                                                   std::string_view fallback_member,
                                                   StaticString terminal) {
    auto complete = detail::clone_in(r, path).operation(terminal);
    NotLoadedDiagnostic result(std::allocator_arg,
                               Allocator(r),
                               path.failure_location(r),
                               path.missing_member().value_or(fallback_member));
    result.attempted_location_ = path.location(r);
    result.original_expression_ = complete.render(r, false);
    result.expression_with_broken_point_ = complete.render(r, true);
    return result;
}

WireNotLoadedDiagnostic NotLoadedDiagnostic::to_wire_with(Memory r,
                                                          JsonFieldNamingProfile profile) const {
    WireNotLoadedDiagnostic result(std::allocator_arg, Allocator(r));
    wire_segments(location, result.location);
    result.instance_path = location.instance_path_with(r, profile);
    result.break_point = break_point;
    wire_segments(attempted_location_, result.attempted_location);
    result.attempted_instance_path = attempted_location_.instance_path_with(r, profile);
    result.break_point_index = result.location.empty() ? 0 : result.location.size() - 1;
    result.original_expression = detail::clone_in(r, original_expression_);
    result.expression_with_broken_point = detail::clone_in(r, expression_with_broken_point_);
    wire_segments(location, result.suggested_fix.location);
    return result;
}

String NotLoadedDiagnostic::to_string(Memory r) const {
    String result("TeaQLNotLoadedError: access_path=", r);
    result += location.native_path(r);
    result += " break_point=";
    result += break_point;
    result += " — select the missing field or relation";
    if (expression_with_broken_point_) {
        result += " expression=";
        result += *expression_with_broken_point_;
    }
    return result;
}
}
