#include "../../examples/generated/include/cpp_examples.hpp"
#include <teaql/runtime/expression_evaluation.hpp>
#include <array>
#include <iostream>
#include <optional>

using namespace teaql;
using cpp_examples::Product;
using cpp_examples::Order;
using cpp_examples::OrderLine;

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <class F>
void rejects(F&& function, const char* message) {
    bool rejected = false;
    try {
        function();
    } catch (const ReferenceError&) {
        rejected = true;
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected, message);
}

using Integer = RuntimeExpression<std::int64_t>;
static_assert(std::is_trivially_destructible_v<ExpressionEvaluation<String>>);
static_assert(std::is_trivially_destructible_v<RuntimeExpression<String>>);

auto product_name(const Product& product) {
    return entity_expression(product,
                             ExpressionPath::root(product.memory_resource(), "E::product(<root>)"),
                             JsonFieldNamingProfile::SnakeCase)
        .andThen("name", "getName", [](EntityBorrow<Product> source) {
            return RuntimeExpression<String>::from_result(source.get().evalName());
        });
}

auto order_lines(const Order& order) {
    return entity_expression(order,
                             ExpressionPath::root(order.memory_resource(), "E::order(<root>)"))
        .andThen("lines", "getLines", [](EntityBorrow<Order> source) {
            return RuntimeExpression<EntityListBorrow<OrderLine>>::from_result(
                GeneratedRelationAccess::list(source.get(), source.get().lines(), "lines"));
        });
}

void scalar_terminals(UserContext& user_context) {
    auto r = user_context.memory_resource();
    for (int state = 0; state < 3; ++state) {
        auto expression =
            (state == 0   ? Integer::value(r, 7)
             : state == 1 ? Integer::null(r)
                          : Integer::not_loaded(r, "unit_price", "this lossy path is not parsed"))
                .with_path(ExpressionPath::root(r, "E::node(<root>)")
                               .member_as("unit_price", "getUnitPrice"));
        auto result = expression.tryEval();
        check(result.isOk() == (state != 2) && result.isErr() == (state == 2),
              "tryEval distinguishes Value, NULL and NotLoaded");
        if (state != 2) {
            check(bool(result.value()) == (state == 0) && (!result.value() || *result.value() == 7),
                  "Successful evaluation retains actual NULL");
        } else {
            check(result.error().location.model_path(r) == "unit_price" &&
                      result.error().to_wire(r).expression_with_broken_point ==
                          "E::node(<root>).getUnitPrice()<broken>.tryEval()",
                  "Structured evaluation uses typed identity and the actual terminal");
        }
        for (std::size_t terminal = 0; terminal < 8; ++terminal) {
            int fallback_calls = 0;
            bool failed = false;
            bool null_unwrap = false;
            try {
                std::int64_t value = 0;
                switch (terminal) {
                case 0: {
                    auto resolved = expression.eval();
                    value = resolved.value_or(-1);
                    break;
                }
                case 1:
                    value = expression.unwrap();
                    break;
                case 2:
                    value = expression.orIfNull(9);
                    break;
                case 3:
                    value = expression.orElseIfNull([&] {
                        ++fallback_calls;
                        return std::int64_t(9);
                    });
                    break;
                case 4:
                    value = expression.orDefaultIfNull();
                    break;
                case 5:
                    value = expression.isNull();
                    break;
                case 6:
                    value = expression.isNotNull();
                    break;
                case 7:
                    value = expression
                                .map([](std::int64_t v) {
                                    return v + 1;
                                })
                                .unwrap();
                    break;
                }
                if (state == 0 && terminal < 5) {
                    check(value == 7, "Loaded values never use fallbacks");
                }
                if (state == 1 && terminal == 2) {
                    check(value == 9, "Explicit fallback handles only NULL");
                }
            } catch (const ExpressionLogicError& error) {
                failed = true;
                constexpr std::array<std::string_view, 8> calls{"eval()",
                                                                "unwrap()",
                                                                "orIfNull(<fallback>)",
                                                                "orElseIfNull(<fallback>)",
                                                                "orDefaultIfNull()",
                                                                "isNull()",
                                                                "isNotNull()",
                                                                "unwrap()"};
                auto expected = String("E::node(<root>).getUnitPrice()<broken>.", r);
                expected += calls[terminal];
                check(error.diagnostic().to_wire(r).expression_with_broken_point == expected,
                      "Throwing terminals preserve precise native call metadata");
                auto human = String("\n💥 [Coding Logic Bug]\n", r);
                human += error.diagnostic().to_string(r);
                human += '\n';
                check(std::string_view(error.what()) == human,
                      "Human logic error uses the structured diagnostic");
            } catch (const std::logic_error& error) {
                null_unwrap = true;
                check(std::string_view(error.what()) == "Value was legitimately null in database!",
                      "Scalar NULL unwrap preserves its own message");
            }
            check(failed == (state == 2) &&
                      null_unwrap == (state == 1 && (terminal == 1 || terminal == 7)),
                  "NULL and NotLoaded cannot be interchanged");
            check(fallback_calls == (state == 1 && terminal == 3 ? 1 : 0),
                  "Fallback factories execute once for actual NULL only");
        }
    }
}

void list_traversal(UserContext& user_context) {
    auto r = user_context.memory_resource();
    auto& order = user_context.make<Order>();
    auto list = order_lines(order);
    int callbacks = 0;
    auto first = list.andThenFirst([&](EntityListBorrow<OrderLine> source) {
        ++callbacks;
        return RuntimeExpression<EntityBorrow<OrderLine>>::null(source.memory_resource());
    });
    auto leaf = first.andThen("unit_price", "getUnitPrice", [&](EntityBorrow<OrderLine> source) {
        ++callbacks;
        return Integer::value(source.memory_resource(), 11);
    });
    auto result = leaf.tryEval();
    auto wire = result.error().to_wire(r);
    check(callbacks == 0 && wire.instance_path == "/lines" &&
              wire.attempted_instance_path == "/lines/0/unitPrice" &&
              wire.expression_with_broken_point ==
                  "E::order(<root>).getLines()<broken>.first().getUnitPrice().tryEval()",
          "Early missing list freezes the break point and retains all later traversal");
    auto size = list.mapOperation("size()", [](EntityListBorrow<OrderLine> source) {
        return source.get().len();
    });
    check(size.tryEval().error().to_wire(r).attempted_instance_path == "/lines",
          "List operations do not invent canonical properties");
    order.lines().loaded();
    auto loaded = order_lines(order);
    auto empty = loaded.andThenElement(2, [](EntityListBorrow<OrderLine> source) {
        return RuntimeExpression<EntityBorrow<OrderLine>>::null(source.memory_resource());
    });
    check(empty.tryEval().isOk() && !empty.tryEval().value(), "Out-of-range loaded access is NULL");
    check(*loaded.mapOperation("size()",
                               [](EntityListBorrow<OrderLine> source) {
                                   return source.get().len();
                               })
                  .tryEval()
                  .value() == 0,
          "A loaded empty list remains a value");
    bool null_relation = false;
    try {
        (void)empty.unwrap();
    } catch (const std::logic_error& error) {
        null_relation =
            std::string_view(error.what()) == "Relation was legitimately null in database!";
    }
    check(null_relation, "Entity NULL unwrap has its distinct contract");
    auto list_result = loaded.tryEval();
    order.lines().data.emplace_back();
    rejects(
        [&] {
            (void)list_result.value();
        },
        "List results reject changed backing storage");
    auto product_ref = user_context.make_ref<Product>();
    auto& product = user_context.get(product_ref);
    auto entity_result =
        entity_expression(product, ExpressionPath::root(r, "E::product(<root>)")).tryEval();
    user_context.destroy(product_ref);
    rejects(
        [&] {
            (void)entity_result.isOk();
        },
        "Entity results validate the original source identity");
}

void domains_and_expiry() {
    GlobalContext global;
    auto source_user_context = global.make_user_context();
    auto destination_user_context = global.make_user_context();
    auto r = source_user_context->memory_resource();
    auto& product = source_user_context->make<Product>();
    product.updateName("A long owned scalar snapshot for explicit destination retention");
    auto expression = product_name(product);
    auto result = expression.tryEval();
    auto retained = result.copyTo(*destination_user_context);
    auto copied = expression.copyTo(*destination_user_context);
    rejects(
        [&] {
            (void)expression.with_path(
                ExpressionPath::root(destination_user_context->memory_resource(), "foreign"));
        },
        "Foreign paths require an explicit destination copy");
    rejects(
        [&] {
            (void)expression.with_path(ExpressionPath::root(r, "same"),
                                       static_cast<JsonFieldNamingProfile>(42));
        },
        "Unknown naming profiles must be rejected");
    auto missing = Integer::not_loaded(r, "name", "ignored")
                       .with_path(ExpressionPath::root(r, "E::node(<root>)").member("name"));
    std::optional<ExpressionLogicError> expired_error;
    std::optional<Ref<ExpressionLogicError>> retained_error;
    try {
        (void)missing.unwrap();
    } catch (const ExpressionLogicError& error) {
        expired_error = error;
        retained_error = source_user_context->make_global<ExpressionLogicError>(error);
    }
    auto missing_result = missing.tryEval();
    auto retained_missing = missing_result.copyTo(*destination_user_context);
    source_user_context.reset();
    rejects(
        [&] {
            (void)result.isOk();
        },
        "Result checks actual Context deletion before storage");
    rejects(
        [&] {
            (void)expression.tryEval();
        },
        "Expression checks actual Context deletion before evaluation");
    rejects(
        [&] {
            (void)missing_result.error();
        },
        "Diagnostics cannot escape their Context implicitly");
    rejects(
        [&] {
            (void)expired_error->diagnostic();
        },
        "Thrown diagnostics reject source Context deletion");
    check(std::string_view(expired_error->what()) == "Expression diagnostic is no longer available",
          "Expired exception rendering remains noexcept and never reads freed data");
    check(retained.isOk() && *retained.value() == copied.unwrap(),
          "Explicit scalar retention survives source deletion");
    check(retained_missing.isErr() && retained_missing.error().break_point == "name",
          "Explicit diagnostic retention survives source deletion");
    check(
        retained_error.has_value() &&
            destination_user_context->get(destination_user_context->rebind_global(*retained_error))
                    .diagnostic()
                    .break_point == "name",
        "Global diagnostics are accessed through the UserContext proxy");
}
}

int main() {
    std::pmr::set_default_resource(std::pmr::null_memory_resource());
    GlobalContext global;
    auto user_context = global.make_user_context();
    scalar_terminals(*user_context);
    list_traversal(*user_context);
    domains_and_expiry();
    std::cout
        << "Runtime tryEval, typed paths, terminal distinctions and explicit domains passed\n";
}
