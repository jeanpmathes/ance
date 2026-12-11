#include <catch2/catch_test_macros.hpp>

#include "ance/ast/Diagnostics.h"
#include "ance/cet/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    // 'if' can also be used as an expression, which returns the value of the taken branch.
    // Unlike in an 'if' statement, the 'else' branch is mandatory for the expression, as
    // an expression must always return a value. The expression form is expanded to a
    // block containing an 'if' statement. As such, for the following 'if' expression...
    //
    // ```ance
    // if CONDITION then THEN else ELSE
    // ```
    // ...the equivalent expansion is:
    //
    // ```ance
    // {
    //     var result: typeof(THEN, ELSE);
    //     if CONDITION then
    //         result := THEN;
    //     else
    //         result := ELSE;
    //     => result
    // }
    // ```
    //
    // The result type is therefore the common type of both branches.

    TEST_CASE("An 'if' expression returns the value of the taken branch", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    assert (if true then 1 else 2) == 1;
    assert (if false then 1 else 2) == 2;
}
)ance",

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE("An 'if' expression requires an 'else' branch", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x: Size := if true then 1;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                     .diagnostic = ast::diagnostics::ExpectedToken,
                     .parameters = test::parameters(std::string {"'else'"}),
                     .location =
                         test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 3, 34)}
                }
            }
        );
    }

    TEST_CASE("The branches of an 'if' expression must have a common type", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x: Size := if true then 1 else true;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                     .diagnostic = cet::diagnostics::NoCommonType,
                     .parameters =
                         test::parameters(std::string {"'Size'"}, std::string {"'Bool'"}),
                     .location =
                         test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 3, 20)}
                }
            }
        );
    }
}
