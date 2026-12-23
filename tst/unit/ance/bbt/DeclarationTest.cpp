#include <catch2/catch_test_macros.hpp>

#include "ance/bbt/Value.h"

#include "ance/bbt/intrinsics/Declaration.h"

namespace ance::bbt::intrinsics
{
    TEST_CASE("Declaration rules accept a variadic parameter only at the end", "[unit]")
    {
        STATIC_CHECK(hasVariadicOnlyAtEnd<>());
        STATIC_CHECK(hasVariadicOnlyAtEnd<Parameter<"first", Size>, Parameter<"second", Size>>());
        STATIC_CHECK(hasVariadicOnlyAtEnd<Parameter<"first", Size>, Variadic<"values", Value>>());
        STATIC_CHECK_FALSE(hasVariadicOnlyAtEnd<Variadic<"values", Value>, Parameter<"last", Size>>());
    }

    TEST_CASE("Declarations with any values and variadic parameters compile", "[unit]")
    {
        struct WithAny : Declaration<WithAny, "with_any", Value(Parameter<"value", Size>)>
        {
        };

        struct WithVariadic
            : Declaration<WithVariadic, "with_variadic", Unit(Parameter<"first", Size>, Variadic<"rest", Value>)>
        {
        };

        STATIC_CHECK(Intrinsic<WithAny>);
        STATIC_CHECK(Intrinsic<WithVariadic>);

        STATIC_CHECK(WithVariadic::has_variadic_parameter);
        STATIC_CHECK_FALSE(WithAny::has_variadic_parameter);
    }
}
