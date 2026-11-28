#include <teaql/runtime.hpp>
#include <iostream>

using namespace teaql;
using namespace teaql::checker_messages;

namespace {
constexpr std::string_view model_source = R"json({
    "schema":"teaql.checker-model/v1","revision":"retained-v1","entities":{
        "Catalog":{"labels":{"en":"catalog"},"fields":[
            {"name":"entry_list","targetType":"Entry","labels":{"en":"entry"},"aliases":["rows"]}]},
        "Entry":{"labels":{"en":"entry"},"fields":[{"name":"name","labels":{"en":"name"}}]}}
})json";
constexpr std::string_view catalog_source = R"json({
    "schema":"teaql.checker-messages/v1","defaultLocale":"en","locales":{
        "en":{"rules":{"checker.minLength":{"two":
            "Keep {field} of {object}: {system} {unit}, length {input_len}; private-contact-314159"},
            "checker.required":{"two":"Review {field} of {object}"}}}}
})json";

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <class Error, class F>
void rejected(F&& call, const char* message) {
    bool caught = false;
    try {
        call();
    } catch (const Error&) {
        caught = true;
    }
    check(caught, message);
}

ObjectLocation path(Memory r) {
    return ObjectLocation::root(r).member("rows").element(0).member("name");
}

void configure(UserContext& user_context) {
    auto r = user_context.memory_resource();
    auto model = CheckerPresentationModel::from_json(r, model_source);
    auto catalog = CheckerMessageCatalog::from_json(r, catalog_source);
    check(bool(model) && bool(catalog), "Retained rendering resources must parse");
    user_context.set_checker_presentation_model(
        user_context, user_context.make<CheckerPresentationModel>(model.value()));
    user_context.set_checker_message_catalog(
        user_context, user_context.make<CheckerMessageCatalog>(catalog.value()));
    auto& metadata = user_context.make<InMemoryMetadataStore>();
    EntityDescriptor entry(std::allocator_arg, Allocator(r), "Entry");
    entry.property("name", DataType::Text);
    entry.audit_mask_fields.emplace_back("name");
    metadata.register_entity(std::move(entry));
    user_context.set_metadata(user_context, metadata);
}

void retained_findings() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto next_user_context = global.make_user_context();
    configure(*user_context);
    auto r = user_context->memory_resource();
    auto source = user_context->make_ref<CheckResults>();
    auto& findings = user_context->get(source);
    findings.emplace_back(
        CheckResult::min_str(r, path(r), 30, "private-contact-314159").with_entity_type("Entry"));
    user_context->translate_check_results_from("Catalog", findings);
    check(*findings[0].message ==
              "Keep name of the 1st entry: 30 Unicode scalar values, length 22; [REDACTED]",
          "Projected templates retain the original length and remove sensitive literal nodes");
    auto global_copy = user_context->make_global<CheckResults>(findings);
    auto sibling_copy = next_user_context->make_ref<CheckResults>(findings);
    ResourceBorrow<const CheckResults> original(
        std::allocator_arg, Allocator(r), findings, teaql::detail::resource_arena(r));
    user_context.reset();
    rejected<ReferenceError>(
        [&] {
            (void)original.get();
        },
        "Actual Context deletion invalidates the original findings borrow");
    auto exercise = [&](const CheckResults& retained) {
        auto destination = next_user_context->memory_resource();
        CheckResults local(retained, destination);
        check(local == retained, "Destination copies preserve all public finding values");
        next_user_context->translate_check_results(local);
        check(*local[0].message ==
                  "Keep name of the 1st entry: 30 Unicode scalar values, length 22; [REDACTED]",
              "Destination copies retain model, safe plans, aliases and original lengths");
        local[0].message.reset();
        next_user_context->translate_check_results(local);
        check(local[0].message->find("private-contact") == String::npos,
              "Clearing a retained projected message cannot reopen a raw resource");
        local[0].rule = CheckRule::Max;
        next_user_context->translate_check_results(local);
        check(local[0].message->find("private-contact") == String::npos &&
                  local[0].message->find("invalid") != String::npos,
              "Changing a projected rule uses safe fallback plans");
    };
    exercise(next_user_context->get(sibling_copy));
    exercise(next_user_context->get(next_user_context->rebind_global(global_copy)));
    next_user_context.reset();
    check(global.live_user_bytes() == 0, "Both deleted Contexts return every arena block");
    auto final_user_context = global.make_user_context();
    auto& retained = final_user_context->get(final_user_context->rebind_global(global_copy));
    check(retained[0].message->find("length 22") != String::npos,
          "A Global destination survives every original User Context");
}

void retained_requests() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto next_user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto copies = [&] {
        auto parsed = CheckerPresentationModel::from_json(r, model_source);
        check(bool(parsed), "The request model must parse");
        auto model = user_context->make_ref<CheckerPresentationModel>(parsed.value());
        auto catalog =
            user_context->make_ref<CheckerMessageCatalog>(CheckerMessageCatalog::builtin(r));
        auto presentation =
            CheckerPresentation::capture(r, user_context->get(model), "Catalog", path(r));
        auto selection = user_context->get(catalog).select(
            Language::English, "checker.required", presentation.shape());
        auto request = user_context->make_ref<CheckerMessageRequest>(
            presentation, user_context->get(catalog), selection, MessageArguments(r));
        auto retained =
            user_context->make_global<CheckerMessageRequest>(user_context->get(request));
        auto sibling =
            next_user_context->make_ref<CheckerMessageRequest>(user_context->get(request));
        auto ordinary = CheckerMessageCatalog::builtin(r);
        rejected<std::invalid_argument>(
            [&] {
                CheckerMessageRequest invalid(
                    r, presentation, ordinary, selection, MessageArguments(r));
            },
            "A stack catalog cannot become a retained request borrow");
        return std::pair{retained, sibling};
    }();
    user_context.reset();
    StandardCheckerMessageRenderer renderer(std::allocator_arg,
                                            Allocator(next_user_context->memory_resource()));
    for (auto reference : {next_user_context->rebind_global(copies.first), copies.second}) {
        const auto& copy = next_user_context->get(reference);
        auto result = renderer.render(next_user_context->memory_resource(), copy);
        check(result && result.value().message == "The name of the 1st entry is required." &&
                  copy.presentation.model_revision() == "retained-v1",
              "Explicit request copies own complete destination catalog and presentation data");
    }
}

struct ThrowingRenderer final : CheckerMessageRenderer {
    using allocator_type = Allocator;

    ThrowingRenderer(std::allocator_arg_t, Allocator) {}

    Result<CheckerMessageOutput, CheckerMessageRenderError>
    render(Memory, const CheckerMessageRequest&) const override {
        throw std::runtime_error("custom renderer failure");
    }
};

void checked_resources_and_unwind() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto r = user_context->memory_resource();
    auto ordinary_model = CheckerPresentationModel::empty(r);
    auto ordinary_catalog = CheckerMessageCatalog::builtin(r);
    StandardCheckerMessageRenderer ordinary_renderer(std::allocator_arg, Allocator(r));
    rejected<std::invalid_argument>(
        [&] {
            user_context->set_checker_presentation_model(*user_context, ordinary_model);
        },
        "Context model assembly requires managed ownership");
    rejected<std::invalid_argument>(
        [&] {
            user_context->set_checker_message_catalog(*user_context, ordinary_catalog);
        },
        "Context catalog assembly requires managed ownership");
    rejected<std::invalid_argument>(
        [&] {
            user_context->set_checker_message_renderer(*user_context, ordinary_renderer);
        },
        "Context renderer assembly requires managed ownership");
    auto renderer = user_context->make_ref<ThrowingRenderer>();
    user_context->set_checker_message_renderer(renderer);
    CheckResults findings(r);
    findings.emplace_back(CheckResult::required(r, ObjectLocation::root(r)));
    rejected<std::runtime_error>(
        [&] {
            user_context->translate_check_results_from("Catalog", findings);
        },
        "Renderer exceptions propagate without replacing the failure");
    auto standard = user_context->make_ref<StandardCheckerMessageRenderer>();
    user_context->set_checker_message_renderer(standard);
    user_context->translate_check_results(findings);
    check(*findings[0].message == "The current object is required.\nLocation: current object",
          "Unwinding restores the previous origin before the next independent translation");
    user_context->destroy(standard);
    findings[0].message.reset();
    findings[0].rule = CheckRule::Min;
    rejected<ReferenceError>(
        [&] {
            user_context->translate_check_results(findings);
        },
        "Destroyed registered renderers fail before invocation");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    retained_findings();
    retained_requests();
    checked_resources_and_unwind();
    std::cout << "Context rendering lifetimes and destination copies verified\n";
}
