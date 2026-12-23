#include <catch2/catch_test_macros.hpp>

#include "ance/cet/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    TEST_CASE(
        "Calling an intrinsic by name checks the arguments against its signature",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    intrinsic "s_add" args (true, 1);
}
)ance",

             .expected_compilation = test::Compilation::FAILURE,
             .expected_output      = {test::error(
                 cet::diagnostics::UnexpectedType,
                 3,
                 29,
                 test::parameters(std::string {"'Bool'"}, std::string {"'Size'"})
             )}}
        );
    }
}
