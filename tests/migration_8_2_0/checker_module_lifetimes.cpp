#include <teaql/runtime.hpp>
#include <iostream>

using namespace teaql;
using namespace teaql::checker_messages;

namespace {
constexpr std::string_view source = R"json({
    "schema":"teaql.checker-model/v1","revision":"module-lifetimes-v1","entities":{
        "Catalog":{"labels":{"en":"catalog"},"fields":[
            {"name":"title","labels":{"en":"retained module title with owned character storage"},
             "aliases":["legacy_title_alias"]}]}}
})json";
constexpr std::string_view replacement = R"json({
    "schema":"teaql.checker-model/v1","revision":"module-lifetimes-v2","entities":{
        "Catalog":{"labels":{"en":"replacement"},"fields":[
            {"name":"title","labels":{"en":"replacement title"},"aliases":["legacy_title_alias"]}]}}
})json";

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void verify(UserContext& user_context) {
    auto r = user_context.memory_resource();
    CheckResults findings(r);
    findings.emplace_back(
        CheckResult::required(r, ObjectLocation::root(r).member("legacy_title_alias")));
    user_context.translate_check_results_from("Catalog", findings);
    check(*findings[0].message ==
              "The retained module title with owned character storage is required.",
          "Installed models retain independent aliases and nested strings");
}

struct Copies {
    Ref<RuntimeModule> source_module, global_module, sibling_module;
    std::unique_ptr<UserContext> installed;
};

void explicit_module_domains() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto next_user_context = global.make_user_context();
    auto copies = [&] {
        auto r = user_context->memory_resource();
        auto parsed = CheckerPresentationModel::from_json(r, source);
        check(bool(parsed), "The retained module model must parse");
        auto reference = user_context->make_ref<RuntimeModule>();
        auto& module = user_context->get(reference);
        module.checker_presentation_model(parsed.value()).language(Language::English);
        return Copies{reference,
                      user_context->make_global<RuntimeModule>(module),
                      next_user_context->make_ref<RuntimeModule>(module),
                      module.into_context(global)};
    }();
    verify(*copies.installed);
    {
        auto changed =
            CheckerPresentationModel::from_json(user_context->memory_resource(), replacement);
        check(bool(changed), "The builder replacement model must parse");
        user_context->get(copies.source_module).checker_presentation_model(changed.value());
    }
    verify(*copies.installed);
    user_context->destroy(copies.source_module);
    verify(*copies.installed);
    user_context.reset();
    verify(*copies.installed);

    next_user_context->get(copies.sibling_module).apply_to(*next_user_context);
    verify(*next_user_context);
    next_user_context->destroy(copies.sibling_module);
    verify(*next_user_context);
    auto rebound = next_user_context->rebind_global(copies.global_module);
    next_user_context->get(rebound).apply_to(*next_user_context);
    verify(*next_user_context);
    copies.installed.reset();
    next_user_context.reset();
    check(global.live_user_bytes() == 0,
          "Every source and receiving User block returns after close");

    auto final_user_context = global.make_user_context();
    auto final_reference = final_user_context->rebind_global(copies.global_module);
    auto installed = final_user_context->get(final_reference).into_context(global);
    final_user_context->destroy(final_reference);
    verify(*installed);
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    explicit_module_domains();
    std::cout << "RuntimeModule models retain explicit destination lifetimes\n";
}
