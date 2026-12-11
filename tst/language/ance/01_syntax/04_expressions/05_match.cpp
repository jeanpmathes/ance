#include <catch2/catch_test_macros.hpp>

#include "ance/cet/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    // Similar to 'match' statements, 'match' expressions can be used to produce a value.
    // These expressions are expanded to a block containing a 'match' statement.
    // As such, for the following 'match' expression...
    // ```ance
    // match CONDITION with { ( PATTERN => EXPRESSION )... }
    // ```
    // ...the equivalent expansion is:
    //
    // ```ance
    // {
    //     var result: typeof(EXPRESSION...);
    //     match CONDITION with
    //     {
    //         ( PATTERN => result := EXPRESSION; )...
    //     }
    //     => result
    // }
    // ```
    //
    // The result type is therefore the common type of all cases.

    TEST_CASE(
        "A 'match' expression produces the value of the first matching case or the "
        "default "
        "case",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    assert (match 2 with
    {
        1 => 10,
        2 | 3 => 20,
        default => 30
    }) == 20;

    assert (match 4 with
    {
        1 => 10,
        2 | 3 => 20,
        default => 30
    }) == 30;
}
)ance",

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE("The results of a 'match' expression must have a common type", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let value: Size := match 1 with
    {
        1 => 10,
        default => true
    };
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                     .diagnostic = cet::diagnostics::NoCommonType,
                     .parameters =
                         test::parameters(std::string {"'Size'"}, std::string {"'Bool'"}),
                     .location =
                         test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 3, 24)}
                }
            }
        );
    }
}
