#include <teaql/runtime.hpp>
#include <iostream>
#include <type_traits>

using namespace teaql;
using namespace teaql::checker_messages;

namespace {
constexpr std::string_view model_source = R"json({
    "schema":"teaql.checker-model/v1","revision":"lifetime-v1","entities":{
        "Catalog":{"labels":{"en":"catalog"},"fields":[
            {"name":"entry_list","targetType":"Entry","labels":{"en":"entry"},"aliases":["rows"]}]},
        "Entry":{"labels":{"en":"entry"},"fields":[{"name":"name","labels":{"en":"name"}}]}}
})json";

constexpr std::string_view catalog_source = R"json({
    "schema":"teaql.checker-messages/v1","defaultLocale":"en","locales":{
        "en":{"rules":{"checker.required":{"two":"Review {field} of {object}"}}}}
})json";

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

ObjectLocation path(Memory r) {
    return ObjectLocation::root(r).member("rows").element(0).member("name");
}

CheckerPresentation make_presentation(UserContext& user_context) {
    auto r = user_context.memory_resource();
    auto parsed = CheckerPresentationModel::from_json(r, model_source);
    check(bool(parsed), "The retained passive model must parse");
    const auto& model = user_context.make<CheckerPresentationModel>(parsed.value());
    return CheckerPresentation::capture(r, model, "Catalog", path(r));
}

void actual_close_and_retention() {
    static_assert(std::is_trivially_destructible_v<CheckerPresentation>);
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto next_user_context = global.make_user_context();
    auto original = make_presentation(*user_context);
    auto retained = user_context->make_global<CheckerPresentation>(original);
    auto sibling = next_user_context->make_ref<CheckerPresentation>(original);
    auto retained_catalog = [&] {
        auto parsed =
            CheckerMessageCatalog::from_json(user_context->memory_resource(), catalog_source);
        check(bool(parsed), "The retained custom catalog must parse");
        return user_context->make_global<CheckerMessageCatalog>(parsed.value());
    }();
    check(original.shape() == MessageShape::Two && original.model_revision() == "lifetime-v1",
          "The finite presentation resolves aliases against its bound model");
    user_context.reset();
    bool closed = false;
    try {
        (void)original.shape();
    } catch (const ReferenceError& error) {
        closed = error.kind() == ReferenceError::Kind::Closed;
    }
    check(closed, "Actual Context deletion invalidates ordinary presentation borrows");
    auto exercise = [&](const CheckerPresentation& presentation) {
        auto r = next_user_context->memory_resource();
        const auto& catalog =
            next_user_context->get(next_user_context->rebind_global(retained_catalog));
        auto selected = catalog.select(Language::English, "checker.required", presentation.shape());
        MessageArguments arguments(r);
        auto rendered = presentation.render(r, catalog, selected, arguments);
        check(
            rendered.message == "Review name of the 1st entry" && rendered.warnings.empty() &&
                presentation.model_revision() == "lifetime-v1",
            "Explicit retention copies the complete model, aliases, templates and nested strings");
    };
    exercise(next_user_context->get(next_user_context->rebind_global(retained)));
    exercise(next_user_context->get(sibling));
    next_user_context.reset();
    check(global.live_user_bytes() == 0, "All User blocks return after both Contexts close");
    auto final_user_context = global.make_user_context();
    const auto& global_presentation =
        final_user_context->get(final_user_context->rebind_global(retained));
    const auto& catalog =
        final_user_context->get(final_user_context->rebind_global(retained_catalog));
    auto r = final_user_context->memory_resource();
    auto selected =
        catalog.select(Language::English, "checker.required", global_presentation.shape());
    auto rendered = global_presentation.render(r, catalog, selected, MessageArguments(r));
    check(rendered.message == "Review name of the 1st entry",
          "Global copies remain valid after both original User Contexts are actually deleted");
}

void model_identity_and_capture() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto parsed = CheckerPresentationModel::from_json(r, model_source);
    check(bool(parsed), "The identity fixture must parse");
    auto model = user_context->make_ref<CheckerPresentationModel>(parsed.value());
    auto presentation =
        CheckerPresentation::capture(r, user_context->get(model), "Catalog", path(r));
    auto relocated = presentation.relocate(
        ObjectLocation::root(r).member("entry_list").element(1).member("name"));
    auto catalog = CheckerMessageCatalog::builtin(r);
    auto selected = catalog.select(Language::English, "checker.required", relocated.shape());
    auto rendered = relocated.render(r, catalog, selected, MessageArguments(r));
    check(rendered.message == "The name of the 2nd entry is required.",
          "Relocation retains the captured model and resolves the new selector");
    user_context->destroy(model);
    bool dead = false;
    try {
        (void)presentation.model_revision();
    } catch (const ReferenceError& error) {
        dead = error.kind() == ReferenceError::Kind::Dead;
    }
    check(dead, "Destroying a managed model invalidates its checked presentations");
    auto ordinary = CheckerPresentationModel::empty(r);
    bool rejected = false;
    try {
        (void)CheckerPresentation::capture(r, ordinary, "Catalog", path(r));
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected, "A stack model cannot enter a retained presentation as an unchecked borrow");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    actual_close_and_retention();
    model_identity_and_capture();
    std::cout
        << "Checker presentations retain explicit Context identities and destination copies\n";
}
