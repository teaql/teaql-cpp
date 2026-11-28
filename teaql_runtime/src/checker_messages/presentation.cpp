#include "support.hpp"
#include <algorithm>

namespace teaql::checker_messages {
namespace {
detail::Labels read_labels(Memory r, const Json& value) {
    detail::Labels labels(r);
    for (const auto& [code, raw] : detail::object(value, true)) {
        auto language = language_from_code(code);
        if (!language || !labels.emplace(*language, detail::text(&raw, true, true)).second) {
            detail::invalid_model();
        }
    }
    return labels;
}

void label_member(detail::Labels& labels, const Json::Object& object, std::string_view name) {
    if (auto* raw = detail::find(object, name)) {
        labels = read_labels(labels.get_allocator().resource(), *raw);
    }
}

String vocabulary(Memory r,
                  const detail::Labels& labels,
                  Language language,
                  std::string_view identity,
                  MessageWarnings& warnings) {
    auto found = labels.find(language);
    auto nonempty = [&](auto position) {
        if (position == labels.end()) {
            return false;
        }
        std::string_view text = position->second;
        teaql::detail::trim(text);
        return !text.empty();
    };
    if (!nonempty(found)) {
        warnings.insert(CheckerMessageWarning::LabelFallback);
        found = labels.find(Language::English);
    }
    String result(r);
    if (nonempty(found)) {
        result = detail::sanitize(r, found->second);
    } else {
        String fallback(identity, r);
        std::ranges::replace(fallback, '_', ' ');
        result = detail::sanitize(r, fallback);
    }
    if (result.empty()) {
        warnings.insert(CheckerMessageWarning::LabelFallback);
        result = "current object";
    }
    return result;
}

struct Step {
    using allocator_type = Allocator;
    std::optional<String> identity;
    const detail::PresentationField* field;
    Vector<std::size_t> indices;

    Step(std::allocator_arg_t,
         Allocator a,
         std::optional<std::string_view> name,
         const detail::PresentationField* field)
        : field(field), indices(a.resource()) {
        if (name) {
            identity.emplace(*name, a.resource());
        }
    }

    Step(std::allocator_arg_t, Allocator a, const Step& other)
        : identity(teaql::detail::clone_in(a.resource(), other.identity)), field(other.field),
          indices(other.indices, a.resource()) {}

    Step(std::allocator_arg_t, Allocator a, Step&& other)
        : Step(std::allocator_arg, a, std::as_const(other)) {}

    Step(const Step&) = delete;
    Step(Step&&) noexcept = default;
};

struct Resolved {
    Vector<Step> steps;
    MessageShape shape;
};

Resolved
resolve(Memory r, const detail::PresentationEntity* entity, const ObjectLocation& location) {
    bool unusual = !entity;
    Vector<Step> steps(r);
    for (const auto& segment : location.segments()) {
        if (auto* name = std::get_if<String>(&segment.data)) {
            auto* field = entity ? entity->field(*name) : nullptr;
            steps.emplace_back(std::string_view(*name), field);
            // Target traversal is resolved by the caller's immutable model.
            entity = nullptr;
        } else {
            if (steps.empty()) {
                steps.emplace_back(std::nullopt, nullptr);
                unusual = true;
            }
            steps.back().indices.emplace_back(std::get<std::size_t>(segment.data));
            if (steps.back().indices.size() > 1) {
                unusual = true;
            }
        }
    }
    if (steps.empty() || !steps.back().indices.empty()) {
        unusual = true;
    }
    auto shape = unusual || steps.size() > 2 ? MessageShape::Deep
                 : steps.size() == 1         ? MessageShape::One
                                             : MessageShape::Two;
    return {std::move(steps), shape};
}

ResourceBorrow<const CheckerPresentationModel> model_borrow(Memory r,
                                                            const CheckerPresentationModel& model) {
    auto& origin = teaql::detail::resource_arena(model.memory_resource());
    if (origin.slot_for_address(&model) == 0) {
        throw std::invalid_argument("Checker presentation requires a managed model");
    }
    auto& destination = teaql::detail::resource_arena(r);
    const auto* selected = &model;
    if (!origin.can_lend_to(destination)) {
        selected = &destination.make<CheckerPresentationModel>(model);
    }
    auto& owner = teaql::detail::resource_arena(selected->memory_resource());
    return ResourceBorrow<const CheckerPresentationModel>(
        std::allocator_arg, Allocator(r), *selected, owner);
}
}

namespace detail {
struct PresentationState {
    using allocator_type = Allocator;
    ResourceBorrow<const CheckerPresentationModel> model;
    std::optional<String> root_type;
    ObjectLocation location;
    MessageShape shape = MessageShape::Deep;

    PresentationState(std::allocator_arg_t,
                      Allocator a,
                      const CheckerPresentationModel& model,
                      std::optional<std::string_view> root,
                      const ObjectLocation& location)
        : model(model_borrow(a.resource(), model)),
          root_type(root ? std::optional<String>(std::in_place, *root, a.resource())
                         : std::nullopt),
          location(std::allocator_arg, a, location) {}
};
}

const detail::PresentationField* detail::PresentationEntity::field(std::string_view key) const {
    auto found = identities.find(key);
    if (found == identities.end()) {
        return nullptr;
    }
    return &fields.find(found->second)->second;
}

std::string_view warning_code(CheckerMessageWarning warning) {
    switch (warning) {
    case CheckerMessageWarning::LabelFallback:
        return "CHECKER_MESSAGE_LABEL_FALLBACK";
    case CheckerMessageWarning::GenericRule:
        return "CHECKER_MESSAGE_GENERIC_RULE";
    case CheckerMessageWarning::RenderFallback:
        return "CHECKER_MESSAGE_RENDER_FALLBACK";
    }
    throw std::logic_error("Unknown Checker message warning");
}

CheckerPresentationModel::CheckerPresentationModel(Memory r)
    : revision_("unconfigured", r), entities_(r), current_object_(r) {
    for (auto language : all_languages) {
        current_object_.emplace(language, detail::default_word(r, language, "currentObject"));
    }
}

CheckerPresentationModel::CheckerPresentationModel(Memory r, const CheckerPresentationModel& other)
    : revision_(other.revision_, r), entities_(other.entities_, r),
      current_object_(other.current_object_, r) {}

CheckerPresentationModel CheckerPresentationModel::empty(Memory r) {
    return CheckerPresentationModel(r);
}

Result<CheckerPresentationModel, RuntimeError>
CheckerPresentationModel::from_json(Memory r, std::string_view source) {
    using Output = Result<CheckerPresentationModel, RuntimeError>;
    try {
        auto value = detail::strict_json(r, source);
        const auto& root = detail::object(value, true);
        detail::keys(root, {"schema", "revision", "entities", "currentObject"}, true);
        if (detail::text(detail::find(root, "schema"), true) != "teaql.checker-model/v1") {
            detail::invalid_model();
        }
        CheckerPresentationModel out(r);
        out.revision_ = detail::text(detail::find(root, "revision"), true, true);
        if (auto* labels = detail::find(root, "currentObject")) {
            for (auto& [language, text] : read_labels(r, *labels)) {
                out.current_object_.insert_or_assign(language, std::move(text));
            }
        }
        auto* raw_entities = detail::find(root, "entities");
        if (!raw_entities) {
            detail::invalid_model();
        }
        for (const auto& [identity, raw] : detail::object(*raw_entities, true)) {
            auto trimmed = std::string_view(identity);
            teaql::detail::trim(trimmed);
            if (trimmed.empty()) {
                detail::invalid_model();
            }
            const auto& entity_data = detail::object(raw, true);
            detail::keys(entity_data, {"labels", "fields"}, true);
            detail::PresentationEntity entity(r);
            label_member(entity.labels, entity_data, "labels");
            auto* raw_fields = detail::find(entity_data, "fields");
            auto* fields = raw_fields ? std::get_if<Json::Array>(&raw_fields->data) : nullptr;
            if (!fields) {
                detail::invalid_model();
            }
            for (const auto& raw_field : *fields) {
                const auto& field_data = detail::object(raw_field, true);
                detail::keys(
                    field_data, {"name", "targetType", "labels", "classifiers", "aliases"}, true);
                detail::PresentationField field(r);
                field.name = detail::text(detail::find(field_data, "name"), true, true);
                if (auto* target = detail::find(field_data, "targetType")) {
                    field.target.emplace(detail::text(target, true, true), r);
                }
                label_member(field.labels, field_data, "labels");
                label_member(field.classifiers, field_data, "classifiers");
                if (auto* aliases = detail::find(field_data, "aliases")) {
                    auto* list = std::get_if<Json::Array>(&aliases->data);
                    if (!list) {
                        detail::invalid_model();
                    }
                    for (const auto& alias : *list) {
                        field.aliases.emplace_back(detail::text(&alias, true, true));
                    }
                }
                auto insert = [&](std::string_view key) {
                    if (!entity.identities.emplace(String(key, r), field.name).second) {
                        detail::invalid_model();
                    }
                };
                insert(field.name);
                for (const auto& alias : field.aliases) {
                    insert(alias);
                }
                auto name = String(field.name, r);
                entity.fields.emplace(std::move(name), std::move(field));
            }
            out.entities_.emplace(identity, std::move(entity));
        }
        return Output::ok(r, std::move(out));
    } catch (detail::InvalidData error) {
        return Output::err(r, detail::invalid_error(r, error));
    }
}

Result<CheckerPresentationModel, RuntimeError>
CheckerPresentationModel::merge(const CheckerPresentationModel& other) const {
    auto r = memory_resource();
    using Output = Result<CheckerPresentationModel, RuntimeError>;
    if (entities_.empty() && revision_ == "unconfigured") {
        return Output::ok(r, CheckerPresentationModel(r, other));
    }
    CheckerPresentationModel merged(r, *this);
    if (other.entities_.empty() && other.revision_ == "unconfigured") {
        return Output::ok(r, std::move(merged));
    }
    for (const auto& [identity, entity] : other.entities_) {
        auto previous = merged.entities_.find(identity);
        if (previous != merged.entities_.end()) {
            if (!(previous->second == entity)) {
                return Output::err(r, detail::invalid_error(r, {true}));
            }
        } else {
            merged.entities_.emplace(identity, entity);
        }
    }
    for (const auto& [language, label] : other.current_object_) {
        auto previous = merged.current_object_.find(language);
        if (previous != merged.current_object_.end() && previous->second != label) {
            return Output::err(r, detail::invalid_error(r, {true}));
        }
        merged.current_object_.insert_or_assign(language, label);
    }
    if (merged.entities_ != entities_) {
        merged.revision_ += '+';
        merged.revision_ += other.revision_;
    }
    return Output::ok(r, std::move(merged));
}

CheckerPresentation::CheckerPresentation(Memory r,
                                         const CheckerPresentationModel& model,
                                         std::optional<std::string_view> root,
                                         const ObjectLocation& location)
    : state_([&] {
          auto& owner = teaql::detail::resource_arena(r);
          auto& state = owner.make<detail::PresentationState>(model, root, location);
          return ResourceBorrow<detail::PresentationState>(
              std::allocator_arg, Allocator(r), state, owner);
      }()) {
    const auto& bound = state_.get().model.get();
    auto entry = root ? bound.entities_.find(*root) : bound.entities_.end();
    state_.get().shape =
        resolve(r, entry == bound.entities_.end() ? nullptr : &entry->second, location).shape;
}

CheckerPresentation::CheckerPresentation(Memory r, const CheckerPresentation& other)
    : CheckerPresentation(r,
                          other.state_.get().model.get(),
                          other.state_.get().root_type
                              ? std::optional<std::string_view>(*other.state_.get().root_type)
                              : std::nullopt,
                          other.state_.get().location) {}

CheckerPresentation CheckerPresentation::capture(Memory r,
                                                 const CheckerPresentationModel& model,
                                                 std::optional<std::string_view> root,
                                                 const ObjectLocation& location) {
    return CheckerPresentation(r, model, root, location);
}

MessageShape CheckerPresentation::shape() const {
    const auto& state = state_.get();
    (void)state.model.get();
    return state.shape;
}

std::string_view CheckerPresentation::model_revision() const {
    return state_.get().model.get().revision();
}

CheckerPresentation CheckerPresentation::relocate(const ObjectLocation& location) const {
    const auto& state = state_.get();
    return CheckerPresentation(memory_resource(),
                               state.model.get(),
                               state.root_type ? std::optional<std::string_view>(*state.root_type)
                                               : std::nullopt,
                               location);
}

CheckerMessageOutput CheckerPresentation::render(Memory r,
                                                 const CheckerMessageCatalog& catalog,
                                                 const MessageSelection& selection,
                                                 const MessageArguments& safe_arguments) const {
    const auto& state = state_.get();
    const auto& model = state.model.get();
    const auto language = selection.language;
    CheckerMessageOutput output(r);
    auto current = [&] {
        return vocabulary(r, model.current_object_, language, "current object", output.warnings);
    };
    const detail::PresentationEntity* entity = nullptr;
    if (state.root_type) {
        auto found = model.entities_.find(*state.root_type);
        if (found != model.entities_.end()) {
            entity = &found->second;
        }
    }
    auto root = entity ? vocabulary(r, entity->labels, language, *state.root_type, output.warnings)
                       : current();
    auto resolved = resolve(r, entity, state.location);
    // Resolve each field's passive target without consulting a loaded entity graph.
    for (auto& step : resolved.steps) {
        if (!step.identity) {
            continue;
        }
        step.field = entity ? entity->field(*step.identity) : nullptr;
        auto target = step.field && step.field->target ? model.entities_.find(*step.field->target)
                                                       : model.entities_.end();
        entity = target == model.entities_.end() ? nullptr : &target->second;
    }
    auto label = [&](const Step& step) {
        detail::Labels empty(r);
        return vocabulary(r,
                          step.field ? step.field->labels : empty,
                          language,
                          step.field      ? std::string_view(step.field->name)
                          : step.identity ? std::string_view(*step.identity)
                                          : std::string_view("current object"),
                          output.warnings);
    };
    const auto* leaf = resolved.steps.empty() ? nullptr : &resolved.steps.back();
    MessageArguments args(r);
    for (const auto& [key, value] : safe_arguments) {
        if (key == "system" || key == "input" || key == "input_len" || key == "unit") {
            args.emplace(key, value);
        }
    }
    args.emplace("field", leaf && leaf->identity ? label(*leaf) : String(root, r));
    auto owner_count =
        resolved.steps.size() - std::size_t(leaf && leaf->identity && leaf->indices.empty());
    Vector<String> owners(r);
    for (std::size_t i = 0; i < owner_count; ++i) {
        const auto& step = resolved.steps[i];
        auto relation = step.identity ? label(step) : String(root, r);
        if (step.indices.empty()) {
            owners.emplace_back(catalog.reference(r, language, relation));
        } else {
            for (std::size_t offset = 0; offset < step.indices.size(); ++offset) {
                auto item_label = offset == 0 ? String(relation, r) : current();
                std::string_view classifier =
                    language == Language::Chinese || language == Language::TraditionalChinese ? "项"
                                                                                              : "";
                if (step.field) {
                    if (auto found = step.field->classifiers.find(language);
                        found != step.field->classifiers.end()) {
                        classifier = found->second;
                    }
                }
                owners.emplace_back(catalog.item(r,
                                                 language,
                                                 item_label,
                                                 step.indices[offset],
                                                 detail::sanitize(r, classifier)));
            }
        }
    }
    args.emplace("object", owners.empty() ? root : owners.front());
    String path(r);
    if (owners.empty()) {
        path = root;
    } else {
        auto separator = catalog.separator(r, language);
        for (std::size_t i = 0; i < owners.size(); ++i) {
            if (i != 0) {
                path += separator;
            }
            path += owners[i];
        }
    }
    args.emplace("objectPath", std::move(path));
    output.message = selection.render(r, args);
    return output;
}
}
