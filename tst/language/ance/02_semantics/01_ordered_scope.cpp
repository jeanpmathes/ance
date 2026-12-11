#include <catch2/catch_test_macros.hpp>

#include "ance/cet/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    // Ordered scopes impose an order of declaration, which is the order of statements
    // within the scope. This means names can only be resolved after they have been
    // defined. If a name is defined multiple times, the most recent declaration is used.
    //
    // When declaring a name within a nested scope, this hides the outer name within the
    // nested scope. Hiding is only allowed when none of the previous statements of the
    // nested scope use that outer name. This serves to keep code more understandable.
    //
    // The main file is an ordered scope on the top level, as are the bodies of functions.
    //
    // A name declared in an ordered scope can be erased using the 'erase' statement.
    // This makes the name unresolvable for all statements below. Only a name declared
    // directly in the current scope can be erased. Erasing a name that hides an enclosing
    // declaration does not expose the enclosing declaration again, for the same
    // reason of keeping code understandable as hiding after use.

    TEST_CASE(
        "A defined name can be used afterwards in the same ordered scope",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x: String := "value";
    log1str(x);
}
)ance",

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::INFO,
                          .diagnostic = cet::diagnostics::Log,
                          .parameters = test::parameters(std::string {"value"})}
                }
            }
        );
    }

    TEST_CASE("A name cannot be used if it has not been defined earlier", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    log1str(x);

    let x: String := "value";
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                          .diagnostic = cet::diagnostics::UnresolvedName,
                          .parameters = test::parameters(
                         core::Identifier::make("x", core::Location::nowhere())
                     ),
                          .location =
                              test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 3, 13)}
                }
            }
        );
    }

    TEST_CASE(
        "A nested ordered scope can declare a name that hides an enclosing declaration",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x: String := "outer";
    assert x == "outer";

    {
        let x: Bool := true;
        assert x;
    }

    assert x == "outer";
}
)ance",

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE("A nested ordered scope cannot hide an outer used name", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x: String := "outer";

    {
        log1str(x);

        let x: String := "inner";
    }
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::INFO,
                          .diagnostic = cet::diagnostics::Log,
                          .parameters = test::parameters(std::string {"outer"})},
                    {.level      = core::DiagnosticLevel::ERROR,
                          .diagnostic = cet::diagnostics::LateShadowing,
                          .parameters = test::parameters(
                         core::Identifier::make("x", core::Location::nowhere())
                     ),
                          .location =
                              test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 8, 9)}
                }
            }
        );
    }

    TEST_CASE("A defined name can be erased", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x: String := "value";

    erase x;
}
)ance",

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE("An erased name cannot be used afterwards", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x: String := "value";

    erase x;

    log1str(x);
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                          .diagnostic = cet::diagnostics::UnresolvedName,
                          .parameters = test::parameters(
                         core::Identifier::make("x", core::Location::nowhere())
                     ),
                          .location =
                              test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 7, 13),
                          .annotations = {
                         {.parameters = test::parameters(
                              core::Identifier::make("x", core::Location::nowhere())
                          ),
                               .location = test::SourceLocation::
                                   inPosition(test::MAIN_SOURCE_FILE, 5, 11)}
                     }}
                }
            }
        );
    }

    TEST_CASE("A name can only be erased in the scope it was declared in", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x: String := "value";

    {
        erase x;
    }
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                          .diagnostic = cet::diagnostics::CannotEraseOuterName,
                          .parameters = test::parameters(
                         core::Identifier::make("x", core::Location::nowhere())
                     ),
                          .location =
                              test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 6, 15)}
                }
            }
        );
    }

    TEST_CASE(
        "Erasing a name that hides an enclosing declaration does not expose the "
        "enclosing declaration",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    let x: String := "outer";

    {
        let x: String := "inner";
        erase x;

        log1str(x);
    }
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::ERROR,
                          .diagnostic = cet::diagnostics::UnresolvedName,
                          .parameters = test::parameters(
                         core::Identifier::make("x", core::Location::nowhere())
                     ),
                          .location =
                              test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 9, 17),
                          .annotations = {
                         {.parameters = test::parameters(
                              core::Identifier::make("x", core::Location::nowhere())
                          ),
                               .location = test::SourceLocation::
                                   inPosition(test::MAIN_SOURCE_FILE, 6, 13)},
                         {.parameters = test::parameters(
                              core::Identifier::make("x", core::Location::nowhere())
                          ),
                               .location = test::SourceLocation::
                                   inPosition(test::MAIN_SOURCE_FILE, 7, 15)}
                     }}
                }
            }
        );
    }
}
