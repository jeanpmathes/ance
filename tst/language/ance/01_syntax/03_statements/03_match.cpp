#include <catch2/catch_test_macros.hpp>

#include "ance/cet/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    // The language allows comparing a value against a set of patterns using the 'match'
    // statement, which is similar to, for example, the switch statement of many
    // languages. The patterns apply as if checked in order, with (only) the first
    // matching pattern being chosen. The used patterns must match the type of the matched
    // value. The 'default' pattern can be used to match any value.
    //
    // Any match statement must be exhaustive, which means all values are covered by at
    // least one pattern.

    TEST_CASE(
        "A 'match' statement executes the first matching case or the default case",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    match 2 with
    {
        1 => log1str("NOT OK");
        2 | 3 => log1str("OK");
        default => log1str("NOT OK");
    }

    match 4 with
    {
        1 => log1str("NOT OK");
        2 | 3 => log1str("NOT OK");
        default => log1str("OK");
    }
}
)ance",

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::INFO,
                          .diagnostic = cet::diagnostics::Log,
                          .parameters = test::parameters(std::string {"OK"}),
                          .location   = {}},
                    {.level      = core::DiagnosticLevel::INFO,
                          .diagnostic = cet::diagnostics::Log,
                          .parameters = test::parameters(std::string {"OK"}),
                          .location   = {}}
                }
            }
        );
    }

    TEST_CASE(
        "A 'match' statement pattern must have the type of the matched value",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    match 1 with
    {
        true => log1str("NOT OK");
        default => log1str("NOT OK");
    }
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                          .diagnostic = cet::diagnostics::UnexpectedType,
                          .parameters =
                              test::parameters(std::string {"'Bool'"}, std::string {"'Size'"}),
                          .location =
                              test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 5, 9)}
                }
            }
        );
    }

    TEST_CASE("A 'match' statement must be exhaustive", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    match 1 with
    {
        1 => log1str("OK");
        2 => log1str("NOT OK");
    }
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                          .diagnostic = cet::diagnostics::IncompleteMatch,
                          .parameters = test::parameters(std::string {"'Size'"}),
                          .location =
                              test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 3, 5)}
                }
            }
        );
    }

    TEST_CASE(
        "A 'match' pattern covered by a preceding pattern causes a warning",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    match 1 with
    {
        1 => log1str("OK");
        1 => log1str("NOT OK");
        default => log1str("NOT OK");
    }
}
)ance",

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::WARNING,
                          .diagnostic = cet::diagnostics::UnreachablePattern,
                          .parameters = test::parameters(),
                          .location =
                              test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 6, 9),
                          .annotations =
                              {{.parameters = test::parameters(),
                                .location   = test::SourceLocation::
                                    inPosition(test::MAIN_SOURCE_FILE, 5, 9)}}},
                    {.level      = core::DiagnosticLevel::INFO,
                          .diagnostic = cet::diagnostics::Log,
                          .parameters = test::parameters(std::string {"OK"}),
                          .location   = {}}
                }
            }
        );
    }

    TEST_CASE(
        "A 'match' pattern covered by a preceding pattern in the same casecauses a "
        "warning",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    match 1 with
    {
        1 | 2 | 1 => log1str("OK");
        default => log1str("NOT OK");
    }
}
)ance",

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::WARNING,
                          .diagnostic = cet::diagnostics::UnreachablePattern,
                          .parameters = test::parameters(),
                          .location =
                              test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 5, 17),
                          .annotations =
                              {{.parameters = test::parameters(),
                                .location   = test::SourceLocation::
                                    inPosition(test::MAIN_SOURCE_FILE, 5, 9)}}},
                    {.level      = core::DiagnosticLevel::INFO,
                          .diagnostic = cet::diagnostics::Log,
                          .parameters = test::parameters(std::string {"OK"}),
                          .location   = {}}
                }
            }
        );
    }

    TEST_CASE(
        "A 'match' pattern after the default pattern causes a warning",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    match 1 with
    {
        default => log1str("OK");
        1 => log1str("NOT OK");
    }
}
)ance",

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::WARNING,
                          .diagnostic = cet::diagnostics::UnreachablePattern,
                          .parameters = test::parameters(),
                          .location =
                              test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 6, 9),
                          .annotations =
                              {{.parameters = test::parameters(),
                                .location   = test::SourceLocation::
                                    inPosition(test::MAIN_SOURCE_FILE, 5, 9)}}},
                    {.level      = core::DiagnosticLevel::INFO,
                          .diagnostic = cet::diagnostics::Log,
                          .parameters = test::parameters(std::string {"OK"}),
                          .location   = {}}
                }
            }
        );
    }
}
