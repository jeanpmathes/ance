#include <catch2/catch_test_macros.hpp>

#include "ance/cet/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    // An 'assert' statement evaluates a 'Bool' condition.
    // If the condition is 'true', evaluation continues normally.
    // If the condition is 'false', compilation fails and evaluation is stopped.

    TEST_CASE(
        "An 'assert' statement does not stop evaluation when its condition is true",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    assert true;

    log1str("OK");
}
)ance",

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {test::log("OK")}
            }
        );
    }

    TEST_CASE(
        "An 'assert' statement stops evaluation when its condition is false",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    assert false;

    log1str("NOT OK");
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(cet::diagnostics::AssertionFailed, 3, 12)}
            }
        );
    }
}
