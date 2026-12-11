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
            test::SourceTest {
                .source = R"ance(
{
    @#$%
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                          .diagnostic = ast::diagnostics::UnexpectedCharacter,
                          .parameters = test::parameters(),
                          .location =
                              test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 3, 5)}
                }
            }
        );
    }

    TEST_CASE("A missing semicolon is reported after the previous token", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x: Size := 1
    let y: Size := 2;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                     .diagnostic = ast::diagnostics::MissingSemicolon,
                     .parameters = test::parameters(),
                     .location =
                         test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 3, 21)}
                }
            }
        );
    }

    TEST_CASE(
        "A missing semicolon does not hide errors in the next statement",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x: Size := 1
    let y: Size := 2 3;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                     .diagnostic = ast::diagnostics::MissingSemicolon,
                     .parameters = test::parameters(),
                     .location =
                         test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 3, 21)},
                    {.level      = core::DiagnosticLevel::ERROR,
                     .diagnostic = ast::diagnostics::MissingSemicolon,
                     .parameters = test::parameters(),
                     .location =
                         test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 4, 21)}
                }
            }
        );
    }

    TEST_CASE("A missing closing bracket is reported", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x: Size := (1;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                     .diagnostic = ast::diagnostics::ClosingBracketMismatch,
                     .parameters = test::parameters(),
                     .location =
                         test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 3, 22)}
                }
            }
        );
    }

    TEST_CASE("An expression statement cannot start with a prefix operator", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    -a;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                     .diagnostic = ast::diagnostics::UnexpectedToken,
                     .parameters = test::parameters(std::string {"-"}),
                     .location =
                         test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 3, 5)}
                }
            }
        );
    }

    TEST_CASE("A single expected token is named in the error", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x := 1;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                     .diagnostic = ast::diagnostics::ExpectedToken,
                     .parameters = test::parameters(std::string {"':'"}),
                     .location =
                         test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 3, 11)}
                }
            }
        );
    }

    TEST_CASE(
        "A statement with a missing name is rejected without crashing",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
erase ;
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                     .diagnostic = ast::diagnostics::ExpectedToken,
                     .parameters = test::parameters(std::string {"IDENTIFIER"}),
                     .location =
                         test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 2, 7)}
                }
            }
        );
    }

    TEST_CASE("Syntax errors in following statements are reported as well", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x := 1;
    if true then { let y: Size := 2; }
    let z := 3;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                     .diagnostic = ast::diagnostics::ExpectedToken,
                     .parameters = test::parameters(std::string {"':'"}),
                     .location =
                         test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 3, 11)},
                    {.level      = core::DiagnosticLevel::ERROR,
                     .diagnostic = ast::diagnostics::ExpectedToken,
                     .parameters = test::parameters(std::string {"':'"}),
                     .location =
                         test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 5, 11)}
                }
            }
        );
    }
}
