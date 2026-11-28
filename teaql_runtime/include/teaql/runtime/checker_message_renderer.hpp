#pragma once
#include <teaql/runtime/checker_messages.hpp>

namespace teaql::checker_messages {
struct CheckerMessageRequest {
    using allocator_type = Allocator;
    CheckerPresentation presentation;
    ResourceBorrow<const CheckerMessageCatalog> catalog;
    MessageSelection selection;
    MessageArguments safe_arguments;

    CheckerMessageRequest(Memory r,
                          const CheckerPresentation& presentation,
                          const CheckerMessageCatalog& catalog,
                          const MessageSelection& selection,
                          const MessageArguments& arguments)
        : presentation(r, presentation), catalog(bind_catalog(r, catalog)), selection(r, selection),
          safe_arguments(arguments, r) {}

    CheckerMessageRequest(Memory r, const CheckerMessageRequest& other)
        : CheckerMessageRequest(
              r, other.presentation, other.catalog.get(), other.selection, other.safe_arguments) {}

    CheckerMessageRequest(Memory r, CheckerMessageRequest&& other)
        : CheckerMessageRequest(teaql::detail::move_to(r, std::move(other))) {}

    template <class... Args>
    CheckerMessageRequest(std::allocator_arg_t, Allocator a, Args&&... args)
        : CheckerMessageRequest(a.resource(), std::forward<Args>(args)...) {}

    CheckerMessageRequest(const CheckerMessageRequest&) = delete;
    CheckerMessageRequest(CheckerMessageRequest&&) noexcept = default;

    CheckerMessageRequest& operator=(CheckerMessageRequest&& other) {
        return teaql::detail::assign_scoped(*this, std::move(other));
    }

    Memory memory_resource() const {
        return presentation.memory_resource();
    }

private:
    static ResourceBorrow<const CheckerMessageCatalog>
    bind_catalog(Memory r, const CheckerMessageCatalog& catalog) {
        auto& origin = teaql::detail::resource_arena(catalog.memory_resource());
        if (origin.slot_for_address(&catalog) == 0) {
            throw std::invalid_argument("Checker message requests require a managed catalog");
        }
        auto& destination = teaql::detail::resource_arena(r);
        const auto* selected = &catalog;
        if (!origin.can_lend_to(destination)) {
            selected = &destination.make<CheckerMessageCatalog>(catalog);
        }
        return ResourceBorrow<const CheckerMessageCatalog>(
            std::allocator_arg,
            Allocator(r),
            *selected,
            teaql::detail::resource_arena(selected->memory_resource()));
    }
};

struct CheckerMessageRenderError {
    bool operator==(const CheckerMessageRenderError&) const = default;
};

class CheckerMessageRenderer {
public:
    virtual ~CheckerMessageRenderer() = default;
    virtual Result<CheckerMessageOutput, CheckerMessageRenderError>
    render(Memory, const CheckerMessageRequest&) const = 0;
};

class StandardCheckerMessageRenderer final : public CheckerMessageRenderer {
public:
    using allocator_type = Allocator;

    StandardCheckerMessageRenderer(std::allocator_arg_t, Allocator) {}

    Result<CheckerMessageOutput, CheckerMessageRenderError>
    render(Memory r, const CheckerMessageRequest& request) const override {
        return Result<CheckerMessageOutput, CheckerMessageRenderError>::ok(
            r,
            request.presentation.render(
                r, request.catalog.get(), request.selection, request.safe_arguments));
    }
};
}
