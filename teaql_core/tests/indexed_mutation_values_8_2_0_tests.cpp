#include <algorithm>
#include <array>
#include <compare>
#include <concepts>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <memory_resource>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#include <iostream>
#include <limits>
#ifdef TEAQL_MUTATION_VALUES_MODULE
import teaql_runtime;
#else
#include <teaql/core.hpp>
#include <teaql/runtime/context.hpp>
#include <teaql/core/mutation_debug.hpp>
#endif

using namespace teaql;

static_assert(std::ranges::input_range<NamedEntries>);
static_assert(std::ranges::input_range<FieldEntries>);
static_assert(std::same_as<MutationField, teaql::core::MutationField>);
static_assert(std::same_as<NamedEntries, teaql::core::NamedEntries>);
static_assert(std::same_as<FieldEntries, teaql::core::FieldEntries>);

namespace {
constexpr auto& model = ModelSymbols::literal<struct MutationGeneration, "Item">();
constexpr auto& symbols = EntitySymbols::
    literal<struct ItemDefinition, model, EntityTypeId{0}, SymbolNames<"id", "name", "payload">>();
constexpr auto& duplicate = EntitySymbols::
    literal<struct OtherDefinition, model, EntityTypeId{0}, SymbolNames<"id", "name", "payload">>();

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <class Action>
void rejects(Action action, std::string_view message) {
    try {
        action();
    } catch (const std::exception& error) {
        check(error.what() == message, "Wrong rejection or error precedence");
        return;
    }
    throw std::runtime_error("Expected rejection");
}

struct TrackingResource final : std::pmr::memory_resource {
    std::size_t allocations = 0;
    std::size_t outstanding = 0;
    std::optional<std::size_t> fail_at;

    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        const auto index = allocations++;
        if (fail_at == index) {
            throw std::bad_alloc();
        }
        auto* result = std::pmr::new_delete_resource()->allocate(bytes, alignment);
        outstanding += bytes;
        return result;
    }

    void do_deallocate(void* pointer, std::size_t bytes, std::size_t alignment) override {
        outstanding -= bytes;
        std::pmr::new_delete_resource()->deallocate(pointer, bytes, alignment);
    }

    bool do_is_equal(const memory_resource& other) const noexcept override {
        return this == &other;
    }
};

void direct_storage() {
    TrackingResource memory;
    {
        auto values = MutationValues::indexed_with_capacity(&memory, symbols, SIZE_MAX);
        auto count = memory.allocations;
        check(!values.insert_slot(symbols, FieldSlot{1}, Value(&memory, 7)),
              "First insert has no old value");
        check(!values.insert_named("id", Value(&memory, 1)), "Named fixed resolution");
        auto old = values.insert_named("name", Value(&memory, 8));
        check(old && old->try_i64() == 7 && values.len() == 2, "Fixed replacement result");
        check(values.get_slot(symbols, FieldSlot{1})->try_i64() == 8 &&
                  !values.get_slot(duplicate, FieldSlot{1}) &&
                  !values.get_slot(symbols, FieldSlot{9}),
              "Slot reads validate identity and bounds");
        String order(std::pmr::null_memory_resource());
        for (auto [name, value] : values.named_entries()) {
            order += name;
        }
        for (auto [field, value] : values.fields()) {
            check(field.symbols() == &symbols && field.name() == *symbols.field(*field.slot()),
                  "Fixed iteration retains transport identity");
        }
        check(order == "idname" && memory.allocations == count,
              "Reserved fixed operations copy no names or tree nodes");
        rejects(
            [&] {
                values.insert_slot(duplicate, FieldSlot{1}, Value(&memory, 9));
            },
            "cannot mix generated symbol layouts");
        rejects(
            [&] {
                values.insert_slot(duplicate, FieldSlot{9}, Value(&memory, 9));
            },
            "field slot outside generated layout");
        rejects(
            [&] {
                values.bind_symbols(duplicate);
            },
            "cannot mix generated symbol layouts");
        values.bind_symbols(symbols);
        check(values.symbols() == &symbols, "Same-layout binding is a no-op");
        values.insert_named("aaa", Value(&memory, 3));
        values.insert_named("zzz", Value(&memory, 4));
        order = "";
        for (auto [name, value] : values.named_entries()) {
            order += name;
        }
        check(order == "aaaidnamezzz", "Borrowed order merges extras lexically");
        auto fields = std::move(values).into_fields();
        check(fields.size() == 4 && fields[0].first.name() == "id" &&
                  fields[1].first.name() == "name" && fields[2].first.name() == "aaa" &&
                  !fields[2].first.symbols() && values.is_empty(),
              "Consuming field order keeps fixed fields before named extras");
    }
    check(memory.outstanding == 0, "Standalone resources release every owned payload");
}

void cache_and_legacy() {
    TrackingResource memory;
    auto values = MutationValues::indexed(&memory, symbols);
    values.insert_named("name", Value(&memory, "before"));
    const auto& read_only = values;
    auto* first = &static_cast<const Record&>(read_only.fields);
    auto allocations = memory.allocations;
    check(&static_cast<const Record&>(read_only.fields) == first &&
              memory.allocations == allocations && values.symbols() == &symbols,
          "Read-only legacy cache is stable and retains indexed storage");
    auto copied = values.clone_with_capacity(&memory, SIZE_MAX);
    allocations = memory.allocations;
    static_cast<void>(static_cast<const Record&>(std::as_const(copied).fields));
    check(memory.allocations > allocations && copied == values, "Copy resets the named cache");
    values.insert_named("name", Value(&memory, "after"));
    check(static_cast<const Record&>(read_only.fields).find("name")->second.try_text() == "after",
          "Mutation invalidates the compatibility cache");
    values.remove("missing");
    allocations = memory.allocations;
    static_cast<void>(static_cast<const Record&>(read_only.fields));
    check(memory.allocations > allocations, "Even absent removal invalidates a warmed cache");
    values.fields.find("name")->second = Value(&memory, "legacy");
    check(!values.symbols() && values.get("name")->try_text() == "legacy",
          "Writable legacy access demotes storage");
    values.bind_symbols(symbols);
    check(values.symbols() == &symbols && values.get("name")->try_text() == "legacy",
          "Legacy binding resolves once");
    MutationField fixed(&memory, symbols, FieldSlot{1});
    MutationField foreign(&memory, duplicate, FieldSlot{1});
    MutationField named(&memory, "name");
    check(fixed == foreign && fixed == named && (fixed <=> named) == 0,
          "Transport equality and ordering compare names independently of admission");
    MutationValues legacy(&memory);
    legacy.insert_named("name", Value(&memory, String(4096, 'x', &memory)));
    legacy.insert_named("extra", Value(&memory, String(4096, 'y', &memory)));
    auto* text_pointer = std::get<String>(legacy.get("name")->data).data();
    auto* extra_pointer = legacy.get("extra");
    legacy.bind_symbols(symbols);
    check(std::get<String>(legacy.get("name")->data).data() == text_pointer &&
              legacy.get("extra") == extra_pointer,
          "Binding transfers fixed payloads and unknown-name nodes without copying");
    values.insert_named("payload", Value(&memory, std::numeric_limits<double>::quiet_NaN()));
    auto nan_copy = values.clone_with_capacity(&memory, 0);
    check(!(values == values) && !(values == nan_copy),
          "NaN remains non-reflexive without map materialization");
}

void indexed_command_builders() {
    TrackingResource memory;
    InsertCommand insert(std::allocator_arg, Allocator(&memory), "Item");
    UpdateCommand update(std::allocator_arg, Allocator(&memory), "Item", 7u);
    RecoverCommand recover(std::allocator_arg, Allocator(&memory), "Item", 7u, 1);
    auto verify = [&](auto& command) {
        command.values = MutationValues::indexed(&memory, symbols);
        command.value("name", "changed");
        check(command.values.symbols() == &symbols &&
                  command.values.get_slot(symbols, FieldSlot{1})->try_text() == "changed",
              "Command builders use direct insertion and retain indexed bindings");
    };
    verify(insert);
    verify(update);
    verify(recover);
}

void actual_context_deletion() {
    GlobalContext global;
    std::optional<MutationValues> stale;
    std::optional<MutationField> stale_field;
    std::optional<NamedEntries> stale_entries;
    std::optional<NamedEntries::Iterator> stale_iterator;
    std::optional<MutationValues> retained;
    const auto baseline = global.live_user_bytes();
    {
        auto user_context = global.make_user_context();
        auto memory = user_context->memory_resource();
        const auto ids = user_context->allocation_stats().issued_objects;
        stale.emplace(MutationValues::indexed(memory, symbols));
        Value::Object nested(memory);
        nested.emplace(String(128, 'k', memory), Value(memory, String(4096, 'v', memory)));
        Value::List list(memory);
        list.emplace_back(std::move(nested));
        stale->insert_named("payload", Value(memory, std::move(list)));
        stale->insert_named("extra", Value(memory, "value"));
        stale_field.emplace(memory, String(128, 'f', memory));
        stale_entries.emplace(stale->named_entries());
        stale_iterator.emplace(stale_entries->begin());
        static_cast<void>(static_cast<const Record&>(std::as_const(*stale).fields));
        check(user_context->allocation_stats().issued_objects == ids,
              "Internal storage and compatibility caches publish no object IDs");
        const auto& managed_fixed = user_context->make<MutationField>(symbols, FieldSlot{1});
        const auto& managed_named = user_context->make<MutationField>("extra");
        check(managed_fixed.name() == "name" && managed_named.name() == "extra" &&
                  user_context->allocation_stats().issued_objects == ids + 2,
              "Explicit Context factories publish only the requested managed wrappers");
        retained.emplace(global.memory_resource(), *stale);
        user_context.reset();
    }
    check(global.live_user_bytes() == baseline, "Actual User deletion reclaims every arena block");
    auto closed = [](auto action) {
        try {
            action();
        } catch (const ReferenceError& error) {
            check(error.kind() == ReferenceError::Kind::Closed, "Closed Context classification");
            return;
        }
        throw std::runtime_error("Stale access did not reject");
    };
    closed([&] {
        stale->get("payload");
    });
    closed([&] {
        stale_field->name();
    });
    closed([&] {
        stale_entries->begin();
    });
    closed([&] {
        static_cast<void>(**stale_iterator);
    });
    const auto& list = std::get<Value::List>(retained->get("payload")->data);
    const auto& object = std::get<Value::Object>(list[0].data);
    check(list.get_allocator().resource() == global.memory_resource() &&
              object.get_allocator().resource() == global.memory_resource() &&
              object.begin()->first.get_allocator().resource() == global.memory_resource() &&
              std::get<String>(object.begin()->second.data).get_allocator().resource() ==
                  global.memory_resource(),
          "Explicit destination copy propagates through nested keys, containers and strings");
    stale.reset();
    stale_field.reset();
    stale_entries.reset();
    stale_iterator.reset();
    check(retained->symbols() == &symbols, "A retained copy keeps the immutable dictionary");
}

void failure_atomicity() {
    std::size_t failures = 0, successes = 0;
    for (std::size_t offset = 0; offset < 12; ++offset) {
        TrackingResource memory;
        auto values = MutationValues::indexed(&memory, symbols);
        values.insert_named("name", Value(&memory, String(128, 'n', &memory)));
        values.insert_named("extra", Value(&memory, String(128, 'e', &memory)));
        memory.fail_at = memory.allocations + offset;
        try {
            static_cast<void>(values.fields.begin());
            ++successes;
        } catch (const std::bad_alloc&) {
            ++failures;
            check(values.symbols() == &symbols && values.len() == 2 &&
                      values.get("name")->try_text()->size() == 128 &&
                      values.get("extra")->try_text()->size() == 128,
                  "Failed mutable compatibility conversion preserves source values");
        }
    }
    check(failures > 0 && successes > 0, "Failure controls reach rejection and success");
}

void destination_failure_atomicity() {
    std::size_t failures = 0, successes = 0;
    for (std::size_t offset = 0; offset < 16; ++offset) {
        TrackingResource source, destination;
        auto values = MutationValues::indexed(&source, symbols);
        values.insert_named("name", Value(&source, String(128, 'n', &source)));
        values.insert_named("extra", Value(&source, String(128, 'e', &source)));
        destination.fail_at = destination.allocations + offset;
        try {
            auto retained = std::move(values).into_map(&destination);
            check(values.is_empty() && retained.size() == 2 &&
                      std::get<String>(retained.find("name")->second.data)
                              .get_allocator()
                              .resource() == &destination,
                  "Foreign map consumption succeeds only into the explicit destination");
            ++successes;
        } catch (const std::bad_alloc&) {
            ++failures;
            check(values.symbols() == &symbols && values.len() == 2 &&
                      values.get("name")->try_text()->size() == 128 &&
                      values.get("extra")->try_text()->size() == 128,
                  "Failed foreign retention preserves every source value");
        }
    }
    check(failures > 0 && successes > 0, "Foreign failure controls reach both outcomes");
}
}

int main() {
    direct_storage();
    cache_and_legacy();
    indexed_command_builders();
    actual_context_deletion();
    failure_atomicity();
    destination_failure_atomicity();
    std::cout << "Indexed mutation storage, compatibility, ownership and failure controls passed\n";
}
