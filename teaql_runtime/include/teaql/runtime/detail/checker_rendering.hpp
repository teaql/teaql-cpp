#pragma once
#include <teaql/runtime/checker_message_renderer.hpp>
#include <teaql/runtime/context.hpp>

namespace teaql::checker_messages::detail {
struct Origin {
    using allocator_type = Allocator;
    Memory context;
    ResourceBorrow<const CheckerPresentationModel> model;
    String root;

    Origin(Memory r, const CheckerPresentationModel& model, std::string_view root)
        : context(r), model(std::allocator_arg,
                            Allocator(r),
                            model,
                            teaql::detail::resource_arena(model.memory_resource())),
          root(root, r) {}
};

class OriginActivation {
public:
    OriginActivation(const UserContext&,
                     std::string_view root,
                     const ObjectLocation* check_location = nullptr);
    ~OriginActivation();
    OriginActivation(const OriginActivation&) = delete;
    OriginActivation& operator=(const OriginActivation&) = delete;

private:
    GlobalContext& global_;
    Origin* previous_;
    std::optional<Origin> origin_;
};

struct ResourceIdentity {
    std::uint32_t runtime = 0, slot = 0;
    std::uintptr_t owner = 0, context = 0;
    bool operator==(const ResourceIdentity&) const = default;
};

struct Plans;
struct RenderedState;

class MessageEngine {
public:
    static const CheckerMessageCatalog& catalog(const UserContext&);
    static const CheckerPresentationModel& model(const UserContext&);
    static const CheckerMessageRenderer& renderer(const UserContext&);
    static void translate(const UserContext&,
                          CheckResults&,
                          std::string_view source_entity = {},
                          const EntityValues* source_values = nullptr);

private:
    static DefaultResources& defaults(const UserContext&);
    static ResourceIdentity catalog_identity(const UserContext&);
    static ResourceIdentity legacy_identity(const UserContext&);
    static CheckerMessageCatalog project_catalog(Memory,
                                                 const CheckerMessageCatalog&,
                                                 std::string_view rule,
                                                 const Vector<String>&);
    static MessageSelection
    project_selection(Memory, const MessageSelection&, const Vector<String>&);
    static Plans& prepare(Memory, const UserContext&, std::string_view, const Vector<String>&);
    static Plans& fallback(Memory, std::string_view);
    static Plans& project(Memory, const Plans&, const Vector<String>&);
    static void render(const UserContext&,
                       CheckResult&,
                       std::optional<std::size_t>,
                       const Vector<String>&,
                       MessageWarnings&);
};
}
