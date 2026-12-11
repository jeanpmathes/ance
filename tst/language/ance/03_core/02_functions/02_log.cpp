#include <catch2/catch_test_macros.hpp>

#include "ance/cet/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    // The log functions serve to log compiler output during compiletime.
    // All variants of the log functions create messages of level 'INFO'.
    // A multitude of versions exists:
    // log1str: 'String -> Unit'

    TEST_CASE("Intrinsic 'log1str' logs a string", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source = R"ance(
{
    log1str("Hello, World!");
}
)ance",

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::INFO,
                          .diagnostic = cet::diagnostics::Log,
                          .parameters = test::parameters(std::string {"Hello, World!"})}
                }
            }
        );
    }
}
