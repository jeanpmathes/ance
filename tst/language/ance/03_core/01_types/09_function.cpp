#include <catch2/catch_test_macros.hpp>

#include "ance/cet/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    // Functions are values of the 'Function' type and can be created using lambdas or
    // function declarations. Function values can be stored and called, but the type has
    // no default value.

    TEST_CASE("Lambda expressions produce values of type 'Function'", "[language]")
    {
        test::checkSource(
            {.source               = R"ance(
{
    assert typeof(\() { let value: Unit := (); }) == Function;
}
)ance",
             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE("Function declarations bind values of type 'Function'", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    include("declaration.nc", here);
    let function: Function := f;
}
)ance",
                .additional_sources =
                    {{.relative_path = "declaration.nc", .content = R"ance(
public f ()
{}
)ance"}},
             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE("Stored function values can be called", "[language]")
    {
        test::checkSource(
            {.source               = R"ance(
{
    let function: Function := \() : Size => 42;
    assert function () == 42;
}
)ance",
             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE(
        "Functions created inside a called function remain callable after it returns",
        "[language]"
    )
    {
        test::checkSource(
            {.source               = R"ance(
{
    let make: Function := \(): Function { return \(): Size => 42; };
    let inner: Function := make();
    assert inner() == 42;
}
)ance",
             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE("'Function' has no default value", "[language]")
    {
        test::checkSource(
            {.source               = R"ance(
{
    var value: Function;
}
)ance",
                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(
                 cet::diagnostics::NoDefaultValue,
                 3,
                 16,
                 test::parameters(std::string {"'Function'"})
             )}
            }
        );
    }
}
