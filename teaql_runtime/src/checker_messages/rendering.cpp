#include "support.hpp"
#include <teaql/runtime/detail/checker_rendering.hpp>
#include <teaql/runtime/detail/audit_privacy.hpp>
#include <teaql/runtime/detail/ledger_keys.hpp>
#include <teaql/core/detail/debug.hpp>
#include <teaql/core/detail/number_text.hpp>
#include <teaql/core/detail/sha256.hpp>
#include <algorithm>
#include <iostream>

namespace teaql::checker_messages::detail {
namespace {
using Digest = std::array<std::uint8_t, 32>;

Digest digest(std::string_view text) {
    teaql::detail::Sha256 state;
    state.update({reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
    return state.finish();
}

std::optional<Digest> input_digest(const CheckResult& result) {
    if (result.input_value) {
        if (auto* text = std::get_if<String>(&result.input_value->data)) {
            return digest(*text);
        }
    }
    return {};
}

std::optional<std::size_t> input_length(const CheckResult& result) {
    if (result.input_value) {
        if (auto* text = std::get_if<String>(&result.input_value->data)) {
            return std::ranges::count_if(*text, [](unsigned char byte) {
                return (byte & 0xc0) != 0x80;
            });
        }
    }
    return {};
}

String project_text(Memory r, std::string_view text, const Vector<String>& secrets) {
    String out(text, r);
    teaql::detail::checker_scrub(out, secrets);
    return out;
}

MessageTemplate
project_template(Memory r, const MessageTemplate& source, const Vector<String>& secrets) {
    MessageTemplate out(r);
    for (const auto& node : source.nodes) {
        out.nodes.emplace_back(node.argument,
                               node.argument ? String(node.text, r)
                                             : project_text(r, node.text, secrets));
    }
    return out;
}

MessageTemplate legacy_template(Memory r, std::string_view source) {
    MessageTemplate out(r);
    String literal(r);
    for (std::size_t i = 0; i < source.size();) {
        std::string_view selected;
        for (auto name : {"location", "system", "input", "input_len"}) {
            String marker("{", r);
            marker += name;
            marker += '}';
            if (source.substr(i).starts_with(marker)) {
                selected = name;
                break;
            }
        }
        if (!selected.empty()) {
            if (!literal.empty()) {
                out.nodes.emplace_back(false, literal);
                literal.clear();
            }
            out.nodes.emplace_back(true, selected);
            i += selected.size() + 2;
            continue;
        }
        literal += source[i++];
    }
    if (!literal.empty()) {
        out.nodes.emplace_back(false, literal);
    }
    return out;
}

std::string_view rule_key(CheckRule rule) {
    constexpr std::array<std::string_view, 11> keys{"checker.required",
                                                    "checker.invalidType",
                                                    "checker.min",
                                                    "checker.max",
                                                    "checker.minLength",
                                                    "checker.maxLength",
                                                    "checker.contextRootMissing",
                                                    "checker.contextRootMismatch",
                                                    "checker.invalidDeletionState",
                                                    "checker.invalidVersionState",
                                                    "checker.versionExhausted"};
    return keys.at(std::size_t(rule));
}

String scalar(Memory r, const std::optional<Value>& value) {
    if (!value || value->is_null()) {
        return String("null", r);
    }
    return std::visit(
        [&](const auto& item) -> String {
            using T = std::decay_t<decltype(item)>;
            if constexpr (std::same_as<T, String>) {
                return sanitize(r, item);
            }
            if constexpr (std::same_as<T, bool>) {
                return String(item ? "true" : "false", r);
            }
            if constexpr (std::same_as<T, std::int64_t> || std::same_as<T, std::uint64_t>) {
                return Json(r, item).dump(r);
            }
            if constexpr (std::same_as<T, double>) {
                String out(r);
                teaql::detail::append_float(out, item, false);
                return out;
            }
            if constexpr (std::same_as<T, Decimal> || std::same_as<T, Date>) {
                return item.to_string(r);
            }
            if constexpr (std::same_as<T, Timestamp>) {
                return Json(r, item.as_millis()).dump(r);
            }
            return String("[value omitted]", r);
        },
        value->data);
}

MessageArguments arguments(Memory r,
                           const CheckResult& result,
                           std::optional<std::size_t> length,
                           Language language) {
    MessageArguments out(r);
    out.emplace("system", scalar(r, result.system_value));
    out.emplace("input", scalar(r, result.input_value));
    out.emplace("input_len", Json(r, length.value_or(0)).dump(r));
    out.emplace("unit", default_word(r, language, "scalar"));
    return out;
}

void warn(MessageWarnings& seen, CheckerMessageWarning warning) {
    if (seen.insert(warning).second) {
        std::cerr << warning_code(warning) << '\n';
    }
}

bool field_masked(const UserContext& context,
                  std::optional<std::string_view> entity,
                  std::string_view field) {
    if (field.starts_with('#')) {
        return true;
    }
    auto* descriptor = entity ? context.entity(*entity) : nullptr;
    if (!descriptor) {
        return false;
    }
    for (const auto& masked : descriptor->audit_mask_fields) {
        if (masked == field) {
            return true;
        }
        auto canonical = teaql::detail::canonical_field_from_storage(
            context.memory_resource(), *descriptor, masked);
        if (canonical && canonical.value() == field) {
            return true;
        }
    }
    return false;
}

void project_value(Value& value, bool credential, bool masked, Vector<String>& secrets) {
    if ((!credential && !masked) || value.is_null()) {
        return;
    }
    auto r = value.memory_resource();
    auto* text = std::get_if<String>(&value.data);
    Value projected = credential ? Value(r, "[REDACTED]")
                      : text && *text == "[REDACTED]"
                          ? Value(r, value)
                          : teaql::detail::checker_mask_business_value(r, value);
    if (projected != value) {
        teaql::detail::checker_collect_strings(value, secrets);
        secrets.emplace_back(teaql::detail::debug_value(secrets.get_allocator().resource(), value));
        secrets.emplace_back(value.to_json_value(secrets.get_allocator().resource())
                                 .dump(secrets.get_allocator().resource()));
        if (text) {
            secrets.emplace_back(
                teaql::detail::debug_text(secrets.get_allocator().resource(), *text));
        }
        value = std::move(projected);
    }
}
}

struct DefaultResources {
    using allocator_type = Allocator;
    CheckerMessageCatalog catalog;
    CheckerPresentationModel model;
    StandardCheckerMessageRenderer renderer;

    DefaultResources(std::allocator_arg_t, Allocator a)
        : catalog(CheckerMessageCatalog::builtin(a.resource())),
          model(CheckerPresentationModel::empty(a.resource())), renderer(std::allocator_arg, a) {}
};

struct Plan {
    using allocator_type = Allocator;
    bool legacy = false, custom = false, generic = false;
    Language language = Language::English;
    std::optional<MessageSelection> selection;
    std::optional<MessageTemplate> template_;
    Memory resource;

    explicit Plan(Memory r) : resource(r) {}

    Plan(Memory r, const Plan& other)
        : legacy(other.legacy), custom(other.custom), generic(other.generic),
          language(other.language), resource(r) {
        if (other.selection) {
            selection.emplace(r, *other.selection);
        }
        if (other.template_) {
            template_.emplace(r, *other.template_);
        }
    }

    Plan(Memory r, Plan&& other) : Plan(teaql::detail::move_to(r, std::move(other))) {}

    template <class... Args>
    Plan(std::allocator_arg_t, Allocator a, Args&&... args)
        : Plan(a.resource(), std::forward<Args>(args)...) {}

    Plan(const Plan&) = delete;
    Plan(Plan&&) noexcept = default;

    Plan& operator=(Plan&& other) {
        return teaql::detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return resource;
    }
};

struct Plans {
    using allocator_type = Allocator;
    String rule;
    ResourceBorrow<const CheckerMessageCatalog> catalog;
    std::pmr::map<std::pair<Language, MessageShape>, Plan> entries;

    Plans(std::allocator_arg_t,
          Allocator a,
          std::string_view rule,
          const CheckerMessageCatalog& source)
        : rule(rule, a.resource()), catalog([&] {
              auto& owner = teaql::detail::resource_arena(a.resource());
              const auto& copy = owner.make<CheckerMessageCatalog>(source);
              return ResourceBorrow<const CheckerMessageCatalog>(
                  std::allocator_arg, a, copy, owner);
          }()),
          entries(a.resource()) {}

    Plans(std::allocator_arg_t, Allocator a, const Plans& other)
        : Plans(std::allocator_arg, a, other.rule, other.catalog.get()) {
        for (const auto& [key, value] : other.entries) {
            entries.emplace(key, value);
        }
    }

    Memory memory_resource() const {
        return rule.get_allocator().resource();
    }
};

struct RenderedState {
    using allocator_type = Allocator;
    CheckRule rule;
    CheckerPresentation presentation;
    Plans* templates;
    std::optional<String> literal;
    std::optional<std::size_t> input_len;
    std::optional<Digest> input_digest_;
    Digest message_digest;
    bool projected;
    ResourceIdentity catalog_identity, legacy_identity;

    RenderedState(std::allocator_arg_t,
                  Allocator a,
                  CheckRule rule,
                  const CheckerPresentation& presentation,
                  Plans* templates,
                  const std::optional<String>& literal,
                  std::optional<std::size_t> input_len,
                  std::optional<Digest> input_digest,
                  Digest message_digest,
                  bool projected,
                  ResourceIdentity catalog,
                  ResourceIdentity legacy)
        : rule(rule), presentation(a.resource(), presentation), templates(templates),
          literal(teaql::detail::clone_in(a.resource(), literal)), input_len(input_len),
          input_digest_(input_digest), message_digest(message_digest), projected(projected),
          catalog_identity(catalog), legacy_identity(legacy) {}

    RenderedState(std::allocator_arg_t, Allocator a, const RenderedState& other)
        : RenderedState(
              std::allocator_arg,
              a,
              other.rule,
              other.presentation,
              other.templates
                  ? &teaql::detail::resource_arena(a.resource()).make<Plans>(*other.templates)
                  : nullptr,
              other.literal,
              other.input_len,
              other.input_digest_,
              other.message_digest,
              other.projected,
              other.catalog_identity,
              other.legacy_identity) {}

    Memory memory_resource() const {
        return presentation.memory_resource();
    }
};

RenderedState* clone_rendered_state(Memory r, const RenderedState* value) {
    if (!value) {
        return nullptr;
    }
    if (r == value->memory_resource()) {
        return const_cast<RenderedState*>(value);
    }
    return &teaql::detail::resource_arena(r).make<RenderedState>(*value);
}

std::optional<std::size_t> rendered_original_length(const CheckResult& value) {
    return value.presentation_ ? value.presentation_->input_len : std::nullopt;
}

bool has_rendered_state(const CheckResult& value) {
    return value.presentation_ != nullptr;
}

DefaultResources& MessageEngine::defaults(const UserContext& context) {
    if (!context.global_.checker_message_defaults_) {
        context.global_.checker_message_defaults_ = &context.global_.make<DefaultResources>();
    }
    return *context.global_.checker_message_defaults_;
}

const CheckerMessageCatalog& MessageEngine::catalog(const UserContext& context) {
    return context.checker_message_catalog_ ? context.checker_message_catalog_->get()
                                            : defaults(context).catalog;
}

const CheckerPresentationModel& MessageEngine::model(const UserContext& context) {
    return context.checker_presentation_model_ ? context.checker_presentation_model_->get()
                                               : defaults(context).model;
}

const CheckerMessageRenderer& MessageEngine::renderer(const UserContext& context) {
    return context.checker_message_renderer_ ? context.checker_message_renderer_->get()
                                             : defaults(context).renderer;
}

ResourceIdentity MessageEngine::catalog_identity(const UserContext& context) {
    if (!context.checker_message_catalog_) {
        return {};
    }
    const auto& resource = *context.checker_message_catalog_;
    auto& owner = teaql::detail::resource_arena(resource.origin_memory_resource());
    auto& object = resource.get();
    return {context.global_.runtime_identity_,
            owner.slot_for_address(&object),
            reinterpret_cast<std::uintptr_t>(&owner),
            reinterpret_cast<std::uintptr_t>(owner.context_state())};
}

ResourceIdentity MessageEngine::legacy_identity(const UserContext& context) {
    if (!context.i18n_catalog_) {
        return {};
    }
    const auto& resource = *context.i18n_catalog_;
    auto& owner = teaql::detail::resource_arena(resource.origin_memory_resource());
    auto& object = resource.get();
    return {context.global_.runtime_identity_,
            owner.slot_for_address(&object),
            reinterpret_cast<std::uintptr_t>(&owner),
            reinterpret_cast<std::uintptr_t>(owner.context_state())};
}

OriginActivation::OriginActivation(const UserContext& context,
                                   std::string_view root,
                                   const ObjectLocation* check_location)
    : global_(context.global_), previous_(global_.active_checker_origin_) {
    context.check_public();
    if (check_location && ((previous_ && previous_->context == context.memory_resource()) ||
                           !check_location->is_root())) {
        return;
    }
    origin_.emplace(context.memory_resource(), MessageEngine::model(context), root);
    global_.active_checker_origin_ = &*origin_;
}

OriginActivation::~OriginActivation() {
    global_.active_checker_origin_ = previous_;
}

CheckerMessageCatalog MessageEngine::project_catalog(Memory r,
                                                     const CheckerMessageCatalog& source,
                                                     std::string_view rule,
                                                     const Vector<String>& secrets) {
    if (!source.application_) {
        return CheckerMessageCatalog::builtin(r);
    }
    CheckerMessageCatalog out(r);
    for (const auto& [language, locale] : source.locales_) {
        MessageLocale copy(r);
        for (const auto& [key, value] : locale.rules) {
            if (key.first == rule) {
                copy.rules.emplace(std::pair{String(key.first, r), key.second},
                                   project_template(r, value, secrets));
            }
        }
        if (locale.patterns) {
            copy.patterns.emplace(r);
            copy.patterns->reference = project_template(r, locale.patterns->reference, secrets);
            copy.patterns->item = project_template(r, locale.patterns->item, secrets);
            copy.patterns->separator = project_text(r, locale.patterns->separator, secrets);
        }
        out.locales_.emplace(language, std::move(copy));
    }
    return out;
}

MessageSelection MessageEngine::project_selection(Memory r,
                                                  const MessageSelection& value,
                                                  const Vector<String>& secrets) {
    return MessageSelection(r, value.language, project_template(r, value.template_, secrets));
}

Plans& MessageEngine::prepare(Memory r,
                              const UserContext& context,
                              std::string_view rule,
                              const Vector<String>& secrets) {
    auto source = project_catalog(r, catalog(context), rule, secrets);
    auto& result = teaql::detail::resource_arena(r).make<Plans>(rule, source);
    auto builtin = CheckerMessageCatalog::builtin(r);
    for (auto language : all_languages) {
        for (auto shape : {MessageShape::One, MessageShape::Two, MessageShape::Deep}) {
            Plan plan(r);
            bool chosen = false;
            for (auto candidate : {language, Language::English}) {
                if (source.application_) {
                    if (auto selection = source.lookup(candidate, rule, shape)) {
                        plan.selection.emplace(r, std::move(*selection));
                        plan.custom = true;
                        chosen = true;
                        break;
                    }
                }
                if (context.i18n_catalog_) {
                    if (auto text =
                            context.i18n_catalog_->get().application_message(candidate, rule)) {
                        plan.legacy = true;
                        plan.language = candidate;
                        plan.template_.emplace(
                            project_template(r, legacy_template(r, *text), secrets));
                        chosen = true;
                        break;
                    }
                }
                if (auto selected = builtin.lookup(candidate, rule, shape)) {
                    plan.selection.emplace(r, std::move(*selected));
                    chosen = true;
                    break;
                }
            }
            if (!chosen) {
                plan.selection.emplace(r, builtin.select(language, "checker.invalid", shape));
                plan.generic = true;
            }
            result.entries.emplace(std::pair{language, shape}, std::move(plan));
        }
    }
    return result;
}

Plans& MessageEngine::fallback(Memory r, std::string_view rule) {
    auto catalog = CheckerMessageCatalog::builtin(r);
    auto& result = teaql::detail::resource_arena(r).make<Plans>(rule, catalog);
    for (auto language : all_languages) {
        for (auto shape : {MessageShape::One, MessageShape::Two, MessageShape::Deep}) {
            Plan plan(r);
            plan.selection.emplace(r, catalog.select(language, "checker.invalid", shape));
            result.entries.emplace(std::pair{language, shape}, std::move(plan));
        }
    }
    return result;
}

Plans& MessageEngine::project(Memory r, const Plans& source, const Vector<String>& secrets) {
    if (secrets.empty()) {
        return const_cast<Plans&>(source);
    }
    auto catalog = project_catalog(r, source.catalog.get(), source.rule, secrets);
    auto& out = teaql::detail::resource_arena(r).make<Plans>(source.rule, catalog);
    for (const auto& [key, value] : source.entries) {
        Plan plan(r, value);
        const auto project_entry = [&]() {
            if (plan.legacy) {
                plan.template_.emplace(project_template(r, *value.template_, secrets));
                return;
            }
            if (plan.custom) {
                plan.selection.emplace(project_selection(r, *value.selection, secrets));
            }
        };
        project_entry();
        out.entries.emplace(key, std::move(plan));
    }
    return out;
}

void MessageEngine::render(const UserContext& context,
                           CheckResult& result,
                           std::optional<std::size_t> length,
                           const Vector<String>& secrets,
                           MessageWarnings& warnings) {
    auto r = result.memory_resource();
    const auto* previous = result.presentation_;
    auto* origin = context.global_.active_checker_origin_;
    if (origin && origin->context != context.memory_resource()) {
        origin = nullptr;
    }
    auto presentation =
        previous ? previous->presentation.relocate(result.location)
                 : CheckerPresentation::capture(
                       r,
                       origin ? origin->model.get() : model(context),
                       origin ? std::optional<std::string_view>(origin->root) : std::nullopt,
                       result.location);
    bool explicit_message =
        result.message && (!previous || previous->message_digest != digest(*result.message));
    auto catalog_id = catalog_identity(context), legacy_id = legacy_identity(context);
    bool resources_changed = previous && (previous->catalog_identity != catalog_id ||
                                          previous->legacy_identity != legacy_id);
    bool fresh = !previous || previous->rule != result.rule ||
                 (!result.message && resources_changed && !previous->projected);
    Plans* templates = nullptr;
    std::optional<String> literal;
    const auto project_literal = [&]() {
        if (explicit_message) {
            literal.emplace(project_text(r, *result.message, secrets));
            return;
        }
        if (fresh) {
            templates = previous && previous->projected
                            ? &fallback(r, rule_key(result.rule))
                            : &prepare(r, context, rule_key(result.rule), secrets);
            return;
        }
        templates = previous->templates;
        literal = teaql::detail::clone_in(r, previous->literal);
    };
    project_literal();
    String message(r);
    const auto render_message = [&]() {
        if (literal) {
            message = project_text(r, *literal, secrets);
            literal.emplace(message, r);
            return;
        }
        templates = &project(r, *templates, secrets);
        const auto& plan =
            templates->entries.at(std::pair{context.language(), presentation.shape()});
        auto args =
            arguments(r, result, length, plan.legacy ? plan.language : plan.selection->language);
        CheckerMessageOutput output(r);
        const auto populate_arguments = [&]() {
            if (plan.legacy) {
                args.emplace("location",
                             teaql::translate_location(r, Language::English, result.location));
                if (!result.input_value) {
                    args.insert_or_assign(String("input", r), String("-", r));
                }
                if (!result.system_value) {
                    args.insert_or_assign(String("system", r), String("-", r));
                }
                output.message = plan.template_->render(r, args);
                return;
            }
            if (plan.generic) {
                warn(warnings, CheckerMessageWarning::GenericRule);
            }
            const auto& selected_renderer = renderer(context);
            const auto select_renderer = [&]() {
                if (fresh && typeid(selected_renderer) != typeid(StandardCheckerMessageRenderer)) {
                    std::optional<teaql::detail::CheckerCallScope> resource_guard;
                    if (context.checker_message_renderer_ &&
                        context.checker_message_renderer_->origin_memory_resource() !=
                            context.memory_resource()) {
                        resource_guard.emplace(teaql::detail::resource_arena(
                            context.checker_message_renderer_->origin_memory_resource()));
                    }
                    CheckerMessageRequest request(
                        r, presentation, templates->catalog.get(), *plan.selection, args);
                    auto response = selected_renderer.render(r, request);
                    std::string_view trimmed =
                        response ? std::string_view(response.value().message) : std::string_view{};
                    teaql::detail::trim(trimmed);
                    const auto apply_response = [&]() {
                        if (response && !trimmed.empty()) {
                            output = CheckerMessageOutput(r, response.value());
                            output.message = project_text(r, output.message, secrets);
                            literal.emplace(output.message, r);
                            return;
                        }
                        warn(warnings, CheckerMessageWarning::RenderFallback);
                        templates = &fallback(r, rule_key(result.rule));
                        const auto& fallback_plan = templates->entries.at(
                            std::pair{context.language(), presentation.shape()});
                        output = presentation.render(r,
                                                     templates->catalog.get(),
                                                     *fallback_plan.selection,
                                                     MessageArguments(r));
                    };
                    apply_response();
                    return;
                }
                output = presentation.render(r, templates->catalog.get(), *plan.selection, args);
            };
            select_renderer();
        };
        populate_arguments();
        for (auto warning : output.warnings) {
            warn(warnings, warning);
        }
        message = std::move(output.message);
    };
    render_message();
    bool projected = !secrets.empty() || (previous && previous->projected);
    auto* state = &teaql::detail::resource_arena(r).make<RenderedState>(
        result.rule,
        presentation,
        literal ? nullptr : templates,
        literal,
        length,
        input_digest(result),
        digest(message),
        projected,
        fresh ? catalog_id : previous->catalog_identity,
        fresh ? legacy_id : previous->legacy_identity);
    result.presentation_ = state;
    result.message.emplace(std::move(message));
}

void MessageEngine::translate(const UserContext& context,
                              CheckResults& results,
                              std::string_view source_entity,
                              const EntityValues* source_values) {
    auto r = context.memory_resource();
    bool allow = teaql::detail::audit_plaintext_enabled(r);
    Vector<String> secrets(r);
    if (source_values) {
        for (const auto& [field, value] : *source_values) {
            auto copy = Value(r, value);
            project_value(copy,
                          is_credential_log_name(field) ||
                              teaql::detail::checker_has_credentials(value),
                          !allow && field_masked(context, source_entity, field),
                          secrets);
        }
    }
    Vector<std::optional<std::size_t>> lengths(r);
    for (auto& result : results) {
        auto* previous = result.presentation_;
        lengths.emplace_back(previous && previous->input_digest_ == input_digest(result)
                                 ? previous->input_len
                                 : input_length(result));
        bool credential = false;
        std::optional<std::string_view> field;
        for (const auto& segment : result.location.segments()) {
            if (auto* name = std::get_if<String>(&segment.data)) {
                credential |= is_credential_log_name(*name);
                field = *name;
            }
        }
        bool masked =
            !allow && field &&
            field_masked(context,
                         result.entity_type ? std::optional<std::string_view>(*result.entity_type)
                                            : std::nullopt,
                         *field);
        if (result.input_value) {
            project_value(*result.input_value,
                          credential || teaql::detail::checker_has_credentials(*result.input_value),
                          masked,
                          secrets);
        }
        if (result.system_value) {
            const auto& value = *result.system_value;
            bool structured = std::holds_alternative<String>(value.data) || value.try_binary() ||
                              value.as_list() || value.as_object() ||
                              std::holds_alternative<Json>(value.data);
            project_value(*result.system_value,
                          teaql::detail::checker_has_credentials(value) ||
                              (credential && structured),
                          false,
                          secrets);
        }
    }
    std::ranges::sort(secrets, [](const auto& a, const auto& b) {
        return a.size() != b.size() ? a.size() > b.size() : a < b;
    });
    secrets.erase(std::unique(secrets.begin(), secrets.end()), secrets.end());
    MessageWarnings warnings(r);
    for (std::size_t i = 0; i < results.size(); ++i) {
        render(context, results[i], lengths[i], secrets, warnings);
    }
}
}
