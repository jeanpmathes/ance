#include <catch2/catch_test_macros.hpp>

#include "ance/bbt/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    // The language allows declaration of loops using the 'loop' keyword.
    // The loop keyword repeats the contained statement forever, other control flow constructs are needed in combination.
    // Two important control flow statements in this context are 'break' and 'continue', which can only be used within loops.
    // The 'break' statement causes the control flow to leave the innermost loop.
    // The 'continue' statement causes the control flow to begin a new iteration of the loop.
    // Both statements do not have to be immediately within the loop but can be further nested.
    //
    // Loops form control flow and thus should be subject to all standard control flow analysis,
    // including the reachability analysis.

    TEST_CASE(
        "The 'break' statement can be used to break out of the inner-most loop",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    loop break;

    loop
    {
        log1str("A");
        break;
    }

    loop
    {
        {
            log1str("B");
            break;
        }
    }

    log1str("C");
}
)ance",

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {test::log("A"), test::log("B"), test::log("C")}
            }
        );
    }

    TEST_CASE("A 'break' not contained within a loop is invalid", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    break;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(bbt::diagnostics::BreakOutsideLoop, 3, 5)}
            }
        );
    }

    TEST_CASE("A 'continue' not contained within a loop is invalid", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    continue;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                 test::error(bbt::diagnostics::ContinueOutsideLoop, 3, 5)
             }
            }
        );
    }

    TEST_CASE("Code after an endless loop is unreachable", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    include("endless_loop.nc", here);
}
)ance",

                .additional_sources = {{
                    .relative_path = "endless_loop.nc",
                    .content       = R"ance(
public endless ()
{
    loop {}

    log1str("unreachable");
}
)ance",
                }},

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {test::warning(
                 bbt::diagnostics::UnreachableCode,
                 test::SourceLocation::inPosition("endless_loop.nc", 6, 5)
             )}
            }
        );
    }
}
