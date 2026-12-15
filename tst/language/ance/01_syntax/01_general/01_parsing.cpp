#include <catch2/catch_test_macros.hpp>

#include "ance/ast/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    // Invalid syntax must be rejected with a sensible diagnostic instead of crashing the compiler.

    TEST_CASE(
        "Invalid syntax is rejected with a sensible error instead of crashing",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    @#$%
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                 test::error(ast::diagnostics::UnexpectedCharacter, 3, 5)
             }
            }
        );
    }

    TEST_CASE("A missing semicolon is reported after the previous token", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let x: Size := 1
    let y: Size := 2;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(ast::diagnostics::MissingSemicolon, 3, 21)}
            }
        );
    }

    TEST_CASE(
        "A missing semicolon does not hide errors in the next statement",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    let x: Size := 1
    let y: Size := 2 3;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                 test::error(ast::diagnostics::MissingSemicolon, 3, 21),
                 test::error(ast::diagnostics::MissingSemicolon, 4, 21)
             }
            }
        );
    }

    TEST_CASE("A missing closing bracket is reported", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let x: Size := (1;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                 test::error(ast::diagnostics::ClosingBracketMismatch, 3, 22)
             }
            }
        );
    }

    TEST_CASE("An expression statement cannot start with a prefix operator", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    -a;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(
                 ast::diagnostics::UnexpectedToken,
                 3,
                 5,
                 test::parameters(std::string {"-"})
             )}
            }
        );
    }

    TEST_CASE("A single expected token is named in the error", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let x := 1;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(
                 ast::diagnostics::ExpectedToken,
                 3,
                 11,
                 test::parameters(std::string {"':'"})
             )}
            }
        );
    }

    TEST_CASE(
        "A statement with a missing name is rejected without crashing",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
erase ;
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(
                 ast::diagnostics::ExpectedToken,
                 2,
                 7,
                 test::parameters(std::string {"IDENTIFIER"})
             )}
            }
        );
    }

    TEST_CASE("Syntax errors in following statements are reported as well", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let x := 1;
    if true then { let y: Size := 2; }
    let z := 3;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                 test::error(
                     ast::diagnostics::ExpectedToken,
                     3,
                     11,
                     test::parameters(std::string {"':'"})
                 ),
                 test::error(
                     ast::diagnostics::ExpectedToken,
                     5,
                     11,
                     test::parameters(std::string {"':'"})
                 )
             }
            }
        );
    }
}
