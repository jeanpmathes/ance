#include <catch2/catch_test_macros.hpp>

#include "SourceTest.h"

namespace ance
{
    // A block expression runs a sequence of statements in an ordered scope and then
    // provides a result, set with the '=>'. The result can be omitted, in which case the
    // block expression provides the 'Unit' value.

    TEST_CASE("A block expression provides the value of its result", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let y: Size := {
        let x: Size := 1;
        => x + 1
    };

    assert y == 2;
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE("A block expression without a result provides 'Unit'", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let u: Unit := {
        log1str("OK");
    };
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS,
             .expected_output      = {test::log("OK")}}
        );
    }
}
