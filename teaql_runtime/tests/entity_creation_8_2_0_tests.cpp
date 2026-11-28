#include "../../examples/generated/include/cpp_examples.hpp"
#include <teaql/runtime/entity_query.hpp>
#include <teaql/runtime/registry.hpp>
#include <exception>
#include <iostream>
#include <string_view>
#include <type_traits>

using namespace teaql;

namespace {
using Product = cpp_examples::Product;
using Query = EntityQuery<Product, cpp_examples::DataServiceExecutor>;
using Purposed = EntityQuery<Product, cpp_examples::DataServiceExecutor, true>;
constexpr std::string_view failure_message =
    "ENTITY_ID_RESERVATION_FAILED: cannot reserve identity for Product";

static_assert(
    std::same_as<decltype(std::declval<const Purposed&>().newEntity(std::declval<UserContext&>())),
                 Product&>);

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

class CreationIds final : public InternalIdGenerator {
public:
    using allocator_type = Allocator;
    unsigned mode;
    mutable Vector<String> calls;

    CreationIds(std::allocator_arg_t, Allocator allocator, unsigned selected)
        : mode(selected), calls(allocator.resource()) {}

    Result<std::uint64_t, RuntimeError> generate_id(Memory resource,
                                                    std::string_view entity) const override {
        using Output = Result<std::uint64_t, RuntimeError>;
        calls.emplace_back(entity);
        if (mode == 2) {
            return Output::err(resource,
                               RuntimeError::id_generation(resource, "private-key-canary"));
        }
        return Output::ok(resource, mode == 1 ? 0 : 900 + calls.size());
    }
};

auto request(UserContext& user_context) {
    return Query(user_context)
        .comment("Create a product")
        .purpose("Verify identity reservation before object construction");
}

template <class Request>
void rejected_creation(UserContext& user_context,
                       const Request& query,
                       std::string_view expected = failure_message) {
    const auto issued = user_context.allocation_stats().issued_objects;
    bool rejected = false;
    try {
        query.newEntity(user_context);
    } catch (const std::runtime_error& error) {
        check(error.what() == expected,
              "Creation failure names the model without exposing a configured generator error");
        rejected = true;
    }
    check(rejected, "An unusable ID must reject entity creation");
    check(user_context.allocation_stats().issued_objects == issued,
          "Failed ID reservation must not allocate a managed entity");
}

void configured_failure(unsigned mode) {
    GlobalContext global;
    {
        auto user_context = global.make_user_context();
        auto& ids = user_context->make<CreationIds>(mode);
        user_context->set_internal_id_generator(*user_context, ids);
        auto query = request(*user_context);
        rejected_creation(*user_context, query);
        rejected_creation(*user_context, query);
        check(ids.calls.size() == 2 && ids.calls[0] == "Product" && ids.calls[1] == "Product",
              "Each failed attempt passes the canonical model identity exactly once");
        ids.mode = 0;
        auto& value = query.newEntity(*user_context);
        check(value.id() == 903 && value.is_new() && value.is_field_loaded("id"),
              "A corrected generator can create an entity on the same Context and query");
        check(value.entity_runtime_state()->new_keys().size() == 1,
              "Only the successful entity enters its mutation ledger");
    }
    check(global.live_user_bytes() == 0, "Creation payloads are reclaimed with their Context");
}

void exhausted_counter() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto& counter = user_context->make<AtomicCounterIdGenerator>(UINT64_MAX);
    user_context->set_internal_id_generator(*user_context, counter);
    auto query = request(*user_context);
    rejected_creation(*user_context, query);
    rejected_creation(*user_context, query);
}

// A derive-only carrier isolates construction order and Context metadata routing.
// Generated Product above separately qualifies mutation-ledger attachment.
struct CreationAcademy : EntityDefaults<CreationAcademy> {
    using allocator_type = Allocator;
    static constexpr std::string_view ENTITY_NAME = "Academy";
    static constexpr std::string_view ID_SPACE_ENTITY_NAME = "legacy_academy";
    inline static unsigned constructions = 0;
    Memory resource;
    std::uint64_t id = 0;
    std::int64_t version = 0;

    CreationAcademy(std::allocator_arg_t, Allocator allocator) : resource(allocator.resource()) {
        ++constructions;
    }

    Memory memory_resource() const {
        return resource;
    }

    static EntityDescriptor entity_descriptor(Memory memory) {
        EntityDescriptor root(std::allocator_arg, Allocator(memory), "School");
        root.property("id", DataType::U64).id();
        root.property("version", DataType::I64).version();
        EntityDescriptor descriptor(std::allocator_arg, Allocator(memory), ENTITY_NAME);
        descriptor.inherits(root);
        return descriptor;
    }

    static Result<CreationAcademy, EntityError> from_compact_row(Memory, CompactRow) {
        throw std::logic_error("Creation fixture must not decode a database row");
    }

    MutationValues into_values() && {
        MutationValues values(resource);
        values.fields.emplace("id", Value(resource, id));
        values.fields.emplace("version", Value(resource, version));
        return values;
    }

    void update_id(std::uint64_t value) {
        id = value;
    }
};

static_assert(Entity<CreationAcademy>);

void creation_identity(bool registered) {
    GlobalContext global;
    {
        auto user_context = global.make_user_context();
        auto memory = user_context->memory_resource();
        auto& ids = user_context->make<CreationIds>(1);
        user_context->set_internal_id_generator(*user_context, ids);
        auto query = EntityQuery<CreationAcademy, cpp_examples::DataServiceExecutor>(*user_context)
                         .comment("Create an academy")
                         .purpose("Verify canonical identity and inherited allocation");
        if (registered) {
            auto& metadata = user_context->make<InMemoryMetadataStore>();
            // The child owns its full inheritance chain; no root registration is needed.
            metadata.register_entity(CreationAcademy::entity_descriptor(memory));
            user_context->set_metadata(*user_context, metadata);
        }
        auto before = CreationAcademy::constructions;
        for (unsigned mode : {1U, 2U}) {
            ids.mode = mode;
            rejected_creation(*user_context,
                              query,
                              "ENTITY_ID_RESERVATION_FAILED: cannot reserve identity for Academy");
            check(CreationAcademy::constructions == before,
                  "Zero and configured errors reject before running the entity constructor");
            check(user_context->entity_runtime_state().new_keys().empty(),
                  "Failed inherited creation leaves the Context mutation ledger untouched");
        }
        ids.mode = 0;
        auto& value = query.newEntity(*user_context);
        check(
            value.id == 903 && value.memory_resource() == memory &&
                CreationAcademy::constructions == before + 1,
            "Successful creation constructs one entity in the bound Context after reserving its ID");
        const auto expected = registered ? "School" : "Academy";
        check(
            ids.calls.size() == 3 && ids.calls[0] == expected && ids.calls[1] == expected &&
                ids.calls[2] == expected,
            "Context metadata alone selects the family root; legacy aliases cannot bypass lookup");
        auto& replacement = user_context->make<InMemoryMetadataStore>();
        EntityDescriptor root(std::allocator_arg, Allocator(memory), "OtherSchool");
        root.property("id", DataType::U64).id();
        EntityDescriptor child(std::allocator_arg, Allocator(memory), "Academy");
        child.inherits(root);
        replacement.register_entity(std::move(child));
        user_context->set_metadata(*user_context, replacement);
        auto& next = query.newEntity(*user_context);
        check(next.id == 904 && ids.calls.size() == 4 && ids.calls.back() == "OtherSchool" &&
                  CreationAcademy::constructions == before + 2,
              "A reusable query resolves the current authoritative metadata on every reservation");
    }
    check(global.live_user_bytes() == 0,
          "Inherited creation and metadata payloads are reclaimed with the Context");
}

void binding_and_intent() {
    GlobalContext global;
    auto user_context = global.make_user_context();
    auto foreign_user_context = global.make_user_context();
    auto& ids = user_context->make<CreationIds>(0);
    user_context->set_internal_id_generator(*user_context, ids);
    auto& foreign_ids = foreign_user_context->make<CreationIds>(0);
    foreign_user_context->set_internal_id_generator(*foreign_user_context, foreign_ids);
    auto query = request(*user_context);
    bool foreign = false;
    try {
        query.newEntity(*foreign_user_context);
    } catch (const ReferenceError&) {
        foreign = true;
    }
    check(foreign && ids.calls.empty(), "Context binding is checked before reserving an ID");
    auto without_comment = Query(*user_context).purpose("Verify creation intent");
    bool empty_comment = false;
    try {
        without_comment.newEntity(*user_context);
    } catch (const std::invalid_argument&) {
        empty_comment = true;
    }
    check(empty_comment && ids.calls.empty() && foreign_ids.calls.empty(),
          "Binding and intent validation precede ID reservation in either Context");
    user_context->close();
    bool closed = false;
    try {
        query.newEntity(*user_context);
    } catch (const ReferenceError&) {
        closed = true;
    }
    check(closed, "Closed Contexts reject creation before dereferencing query storage");
}

void error_outlives_context() {
    std::exception_ptr retained;
    GlobalContext global;
    {
        auto user_context = global.make_user_context();
        auto& ids = user_context->make<CreationIds>(2);
        user_context->set_internal_id_generator(*user_context, ids);
        auto query = request(*user_context);
        try {
            query.newEntity(*user_context);
        } catch (...) {
            retained = std::current_exception();
        }
    }
    check(global.live_user_bytes() == 0 && retained,
          "The failure remains reportable after all Context blocks have been returned");
    try {
        std::rethrow_exception(retained);
    } catch (const std::runtime_error& error) {
        check(error.what() == failure_message,
              "The safe creation diagnostic does not borrow reclaimed Context memory");
    }
}
}

int main(int argc, char** argv) {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    try {
        if (argc != 2) {
            throw std::invalid_argument("Specify exactly one entity-creation contract");
        }
        const auto contract = std::string_view(argv[1]);
        if (contract == "zero") {
            configured_failure(1);
        } else if (contract == "configured_error") {
            configured_failure(2);
        } else if (contract == "exhausted") {
            exhausted_counter();
        } else if (contract == "binding_intent") {
            binding_and_intent();
        } else if (contract == "error_lifetime") {
            error_outlives_context();
        } else if (contract == "canonical_identity") {
            creation_identity(false);
        } else if (contract == "inherited_identity") {
            creation_identity(true);
        } else {
            throw std::invalid_argument("Unknown entity-creation contract");
        }
        std::cout << "Rust 8.2.0 entity-creation contract passed: " << contract << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
