#pragma once
#include <teaql/core/integer128.hpp>
#include <teaql/runtime/error.hpp>
#include <teaql/runtime/language.hpp>
#include <teaql/runtime/resources.hpp>
#include <set>

namespace teaql::checker_messages {
enum class MessageShape { One, Two, Deep };
enum class CheckerMessageWarning { LabelFallback, GenericRule, RenderFallback };
std::string_view warning_code(CheckerMessageWarning);
String ordinal(Memory, UInt128 position);
String ordinal(Memory, std::uint64_t position);

using MessageArguments = std::pmr::map<String, String, std::less<>>;
using MessageWarnings = std::pmr::set<CheckerMessageWarning>;

namespace detail {
struct TemplateNode {
    using allocator_type = Allocator;
    bool argument;
    String text;

    TemplateNode(std::allocator_arg_t, Allocator a, bool argument, std::string_view text)
        : argument(argument), text(text, a.resource()) {}

    TemplateNode(std::allocator_arg_t, Allocator a, const TemplateNode& other)
        : TemplateNode(std::allocator_arg, a, other.argument, other.text) {}

    TemplateNode(std::allocator_arg_t, Allocator a, TemplateNode&& other)
        : TemplateNode(std::allocator_arg, a, std::as_const(other)) {}

    TemplateNode(const TemplateNode&) = delete;
    TemplateNode(TemplateNode&&) noexcept = default;
};

struct MessageTemplate {
    using allocator_type = Allocator;
    Vector<TemplateNode> nodes;

    explicit MessageTemplate(Memory r) : nodes(r) {}

    MessageTemplate(Memory r, const MessageTemplate& other) : nodes(other.nodes, r) {}

    MessageTemplate(Memory r, MessageTemplate&& other)
        : MessageTemplate(teaql::detail::move_to(r, std::move(other))) {}

    template <class... Args>
    MessageTemplate(std::allocator_arg_t, Allocator a, Args&&... args)
        : MessageTemplate(a.resource(), std::forward<Args>(args)...) {}

    MessageTemplate(const MessageTemplate&) = delete;
    MessageTemplate(MessageTemplate&&) noexcept = default;

    MessageTemplate& operator=(MessageTemplate&& other) {
        return teaql::detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return nodes.get_allocator().resource();
    }

    String render(Memory, const MessageArguments&) const;
};

struct LocationPatterns {
    using allocator_type = Allocator;
    MessageTemplate reference, item;
    String separator;

    explicit LocationPatterns(Memory r) : reference(r), item(r), separator(r) {}

    LocationPatterns(Memory r, const LocationPatterns& other)
        : reference(r, other.reference), item(r, other.item), separator(other.separator, r) {}

    LocationPatterns(Memory r, LocationPatterns&& other)
        : LocationPatterns(teaql::detail::move_to(r, std::move(other))) {}

    template <class... Args>
    LocationPatterns(std::allocator_arg_t, Allocator a, Args&&... args)
        : LocationPatterns(a.resource(), std::forward<Args>(args)...) {}

    LocationPatterns(const LocationPatterns&) = delete;
    LocationPatterns(LocationPatterns&&) noexcept = default;

    LocationPatterns& operator=(LocationPatterns&& other) {
        return teaql::detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return separator.get_allocator().resource();
    }
};

struct MessageLocale {
    using allocator_type = Allocator;
    std::pmr::map<std::pair<String, MessageShape>, MessageTemplate> rules;
    std::optional<LocationPatterns> patterns;

    explicit MessageLocale(Memory r) : rules(r) {}

    MessageLocale(Memory r, const MessageLocale& other);

    MessageLocale(Memory r, MessageLocale&& other)
        : MessageLocale(teaql::detail::move_to(r, std::move(other))) {}

    template <class... Args>
    MessageLocale(std::allocator_arg_t, Allocator a, Args&&... args)
        : MessageLocale(a.resource(), std::forward<Args>(args)...) {}

    MessageLocale(const MessageLocale&) = delete;
    MessageLocale(MessageLocale&&) noexcept = default;

    MessageLocale& operator=(MessageLocale&& other) {
        return teaql::detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return rules.get_allocator().resource();
    }
};
}

struct MessageSelection {
    using allocator_type = Allocator;
    Language language;

    MessageSelection(Memory, Language, detail::MessageTemplate);
    MessageSelection(Memory, const MessageSelection&);

    MessageSelection(Memory r, MessageSelection&& other)
        : MessageSelection(teaql::detail::move_to(r, std::move(other))) {}

    template <class... Args>
    MessageSelection(std::allocator_arg_t, Allocator a, Args&&... args)
        : MessageSelection(a.resource(), std::forward<Args>(args)...) {}

    MessageSelection(const MessageSelection&) = delete;
    MessageSelection(MessageSelection&&) noexcept = default;

    MessageSelection& operator=(MessageSelection&& other) {
        return teaql::detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return template_.memory_resource();
    }

    String render(Memory r, const MessageArguments& arguments) const {
        return template_.render(r, arguments);
    }

private:
    friend class detail::MessageEngine;
    detail::MessageTemplate template_;
};

class CheckerMessageCatalog {
public:
    using allocator_type = Allocator;
    explicit CheckerMessageCatalog(Memory r);
    CheckerMessageCatalog(Memory, const CheckerMessageCatalog&);

    CheckerMessageCatalog(Memory r, CheckerMessageCatalog&& other)
        : CheckerMessageCatalog(teaql::detail::move_to(r, std::move(other))) {}

    template <class... Args>
    CheckerMessageCatalog(std::allocator_arg_t, Allocator a, Args&&... args)
        : CheckerMessageCatalog(a.resource(), std::forward<Args>(args)...) {}

    CheckerMessageCatalog(const CheckerMessageCatalog&) = delete;
    CheckerMessageCatalog(CheckerMessageCatalog&&) noexcept = default;
    CheckerMessageCatalog& operator=(CheckerMessageCatalog&&) = delete;

    Memory memory_resource() const {
        return locales_.get_allocator().resource();
    }

    static CheckerMessageCatalog builtin(Memory);
    static Result<CheckerMessageCatalog, RuntimeError> from_json(Memory, std::string_view);
    std::optional<MessageSelection> lookup(Language, std::string_view rule, MessageShape) const;
    MessageSelection select(Language, std::string_view rule, MessageShape) const;

private:
    friend class CheckerPresentation;
    friend class detail::MessageEngine;
    std::pmr::map<Language, detail::MessageLocale> locales_;
    bool application_ = true;
    std::optional<detail::LocationPatterns> patterns(Language) const;
    String reference(Memory, Language, std::string_view relation) const;
    String item(Memory,
                Language,
                std::string_view relation,
                std::size_t index,
                std::string_view classifier) const;
    String separator(Memory, Language) const;
};

namespace detail {
struct PresentationState;
using Labels = std::pmr::map<Language, String>;

struct PresentationField {
    using allocator_type = Allocator;
    String name;
    std::optional<String> target;
    Labels labels, classifiers;
    Vector<String> aliases;

    explicit PresentationField(Memory r) : name(r), labels(r), classifiers(r), aliases(r) {}

    PresentationField(Memory r, const PresentationField& other)
        : name(other.name, r), target(teaql::detail::clone_in(r, other.target)),
          labels(other.labels, r), classifiers(other.classifiers, r), aliases(other.aliases, r) {}

    PresentationField(Memory r, PresentationField&& other)
        : PresentationField(teaql::detail::move_to(r, std::move(other))) {}

    template <class... Args>
    PresentationField(std::allocator_arg_t, Allocator a, Args&&... args)
        : PresentationField(a.resource(), std::forward<Args>(args)...) {}

    PresentationField(const PresentationField&) = delete;
    PresentationField(PresentationField&&) noexcept = default;

    PresentationField& operator=(PresentationField&& other) {
        return teaql::detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return name.get_allocator().resource();
    }

    bool operator==(const PresentationField&) const = default;
};

struct PresentationEntity {
    using allocator_type = Allocator;
    Labels labels;
    std::pmr::map<String, PresentationField, std::less<>> fields;
    std::pmr::map<String, String, std::less<>> identities;

    explicit PresentationEntity(Memory r) : labels(r), fields(r), identities(r) {}

    PresentationEntity(Memory r, const PresentationEntity& other)
        : labels(other.labels, r), fields(other.fields, r), identities(other.identities, r) {}

    PresentationEntity(Memory r, PresentationEntity&& other)
        : PresentationEntity(teaql::detail::move_to(r, std::move(other))) {}

    template <class... Args>
    PresentationEntity(std::allocator_arg_t, Allocator a, Args&&... args)
        : PresentationEntity(a.resource(), std::forward<Args>(args)...) {}

    PresentationEntity(const PresentationEntity&) = delete;
    PresentationEntity(PresentationEntity&&) noexcept = default;

    PresentationEntity& operator=(PresentationEntity&& other) {
        return teaql::detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return fields.get_allocator().resource();
    }

    bool operator==(const PresentationEntity&) const = default;
    const PresentationField* field(std::string_view) const;
};
}

class CheckerPresentationModel {
public:
    using allocator_type = Allocator;
    explicit CheckerPresentationModel(Memory);
    CheckerPresentationModel(Memory, const CheckerPresentationModel&);

    CheckerPresentationModel(Memory r, CheckerPresentationModel&& other)
        : CheckerPresentationModel(teaql::detail::move_to(r, std::move(other))) {}

    template <class... Args>
    CheckerPresentationModel(std::allocator_arg_t, Allocator a, Args&&... args)
        : CheckerPresentationModel(a.resource(), std::forward<Args>(args)...) {}

    CheckerPresentationModel(const CheckerPresentationModel&) = delete;
    CheckerPresentationModel(CheckerPresentationModel&&) noexcept = default;
    CheckerPresentationModel& operator=(CheckerPresentationModel&&) = delete;

    Memory memory_resource() const {
        return revision_.get_allocator().resource();
    }

    static CheckerPresentationModel empty(Memory);
    static Result<CheckerPresentationModel, RuntimeError> from_json(Memory, std::string_view);

    std::string_view revision() const {
        return revision_;
    }

    Result<CheckerPresentationModel, RuntimeError> merge(const CheckerPresentationModel&) const;
    bool operator==(const CheckerPresentationModel&) const = default;

private:
    friend class CheckerPresentation;
    String revision_;
    std::pmr::map<String, detail::PresentationEntity, std::less<>> entities_;
    detail::Labels current_object_;
};

struct CheckerMessageOutput {
    using allocator_type = Allocator;
    String message;
    MessageWarnings warnings;

    explicit CheckerMessageOutput(Memory r) : message(r), warnings(r) {}

    CheckerMessageOutput(Memory r, const CheckerMessageOutput& other)
        : message(other.message, r), warnings(other.warnings, r) {}

    CheckerMessageOutput(Memory r, CheckerMessageOutput&& other)
        : CheckerMessageOutput(teaql::detail::move_to(r, std::move(other))) {}

    template <class... Args>
    CheckerMessageOutput(std::allocator_arg_t, Allocator a, Args&&... args)
        : CheckerMessageOutput(a.resource(), std::forward<Args>(args)...) {}

    CheckerMessageOutput(const CheckerMessageOutput&) = delete;
    CheckerMessageOutput(CheckerMessageOutput&&) noexcept = default;

    CheckerMessageOutput& operator=(CheckerMessageOutput&& other) {
        return teaql::detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return message.get_allocator().resource();
    }
};

class CheckerPresentation {
public:
    using allocator_type = Allocator;
    CheckerPresentation(Memory,
                        const CheckerPresentationModel&,
                        std::optional<std::string_view> root,
                        const ObjectLocation&);
    CheckerPresentation(Memory, const CheckerPresentation&);

    CheckerPresentation(Memory r, CheckerPresentation&& other)
        : CheckerPresentation(teaql::detail::move_to(r, std::move(other))) {}

    template <class... Args>
    CheckerPresentation(std::allocator_arg_t, Allocator a, Args&&... args)
        : CheckerPresentation(a.resource(), std::forward<Args>(args)...) {}

    CheckerPresentation(const CheckerPresentation&) = delete;
    CheckerPresentation(CheckerPresentation&&) noexcept = default;

    CheckerPresentation& operator=(CheckerPresentation&& other) {
        return teaql::detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return state_.memory_resource();
    }

    static CheckerPresentation capture(Memory,
                                       const CheckerPresentationModel&,
                                       std::optional<std::string_view>,
                                       const ObjectLocation&);
    MessageShape shape() const;
    std::string_view model_revision() const;
    CheckerPresentation relocate(const ObjectLocation&) const;
    CheckerMessageOutput render(Memory,
                                const CheckerMessageCatalog&,
                                const MessageSelection&,
                                const MessageArguments&) const;

private:
    ResourceBorrow<detail::PresentationState> state_;
};
}
