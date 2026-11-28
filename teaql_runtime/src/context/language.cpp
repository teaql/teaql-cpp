#include <teaql/runtime/context.hpp>
#include <teaql/runtime/detail/checker_rendering.hpp>
#include <teaql/runtime/detail/checker_intent.hpp>

namespace teaql {
RuntimeHookResult UserContext::set_language_code(std::string_view code) {
    check_public();
    ensure_mutable();
    auto parsed = language_from_code(code);
    if (!parsed) {
        return RuntimeHookResult::err(memory_resource(),
                                      RuntimeError::unsupported_locale(memory_resource(), code));
    }
    language_ = *parsed;
    return RuntimeHookResult::ok(memory_resource(), std::monostate{});
}

void UserContext::translate_check_results(CheckResults& results) const {
    check_public();
    detail::CheckerCallScope active(detail::resource_arena(memory_resource()));
    checker_messages::detail::MessageEngine::translate(*this, results);
}

void UserContext::translate_check_results_from(std::string_view origin,
                                               CheckResults& results) const {
    check_public();
    detail::CheckerCallScope active(detail::resource_arena(memory_resource()));
    checker_messages::detail::OriginActivation scope(*this, origin);
    checker_messages::detail::MessageEngine::translate(*this, results);
}

void UserContext::translate_check_results_with_values(CheckResults& results,
                                                      std::string_view entity,
                                                      const EntityValues& values) const {
    detail::CheckerCallScope active(detail::resource_arena(memory_resource()));
    checker_messages::detail::MessageEngine::translate(*this, results, entity, &values);
}

void UserContext::set_checker_message_catalog_from(
    Memory origin, const checker_messages::CheckerMessageCatalog& catalog) {
    check_public();
    ensure_mutable();
    auto& owner = detail::resource_arena(origin);
    auto slot = owner.slot_for_address(&catalog);
    if (!slot) {
        throw std::invalid_argument("Checker message catalog must be a managed Context object");
    }
    checker_message_catalog_.emplace(
        std::allocator_arg, Allocator(memory_resource()), catalog, owner, slot);
}

void UserContext::set_checker_message_catalog(
    Ref<checker_messages::CheckerMessageCatalog> catalog) {
    auto& origin = reference_arena(catalog.id(), std::source_location::current());
    set_checker_message_catalog_from(&origin, get(catalog));
}

void UserContext::set_checker_presentation_model_from(
    Memory origin, const checker_messages::CheckerPresentationModel& model) {
    check_public();
    ensure_mutable();
    auto& owner = detail::resource_arena(origin);
    auto slot = owner.slot_for_address(&model);
    if (!slot) {
        throw std::invalid_argument("Checker presentation model must be a managed Context object");
    }
    checker_presentation_model_.emplace(
        std::allocator_arg, Allocator(memory_resource()), model, owner, slot);
}

void UserContext::set_checker_presentation_model(
    Ref<checker_messages::CheckerPresentationModel> model) {
    auto& origin = reference_arena(model.id(), std::source_location::current());
    set_checker_presentation_model_from(&origin, get(model));
}

void UserContext::set_checker_message_renderer_from(
    Memory origin, const checker_messages::CheckerMessageRenderer& renderer) {
    check_public();
    ensure_mutable();
    auto& owner = detail::resource_arena(origin);
    auto slot = owner.slot_for_address(&renderer);
    if (!slot) {
        throw std::invalid_argument("Checker message renderer must be a managed Context object");
    }
    checker_message_renderer_.emplace(
        std::allocator_arg, Allocator(memory_resource()), renderer, owner, slot);
}

RuntimeHookResult UserContext::install_checker_message_catalog(std::string_view source) {
    check_public();
    ensure_mutable();
    auto parsed = checker_messages::CheckerMessageCatalog::from_json(memory_resource(), source);
    if (!parsed) {
        return RuntimeHookResult::err(memory_resource(), std::move(parsed).error());
    }
    const auto& catalog = make<checker_messages::CheckerMessageCatalog>(std::move(parsed).value());
    set_checker_message_catalog_from(memory_resource(), catalog);
    return RuntimeHookResult::ok(memory_resource(), {});
}
}
