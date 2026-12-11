#include <catch2/catch_test_macros.hpp>

#include "ance/cet/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    // The 'pass' statement does nothing.

    TEST_CASE("Using the 'pass' statement produces no output", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source               = R"ance(
{
    if true then pass;
    else log1str("NOT OK");

    log1str("OK");
}
)ance",
                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::INFO,
                     .diagnostic = cet::diagnostics::Log,
                     .parameters = test::parameters(std::string {"OK"}),
                     .location   = {}}
                }
            }
        );
    }
}
