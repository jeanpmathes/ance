#include <catch2/catch_test_macros.hpp>

#include "ance/ast/Diagnostics.h"

#include "ance/cet/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    // Local name bindings are declared using 'let' and 'var'.
    // The 'let' keyword declares a constant, while 'var' declares a variable.
    // This means when accessing, the type is '&T' or '&var T' respectively.
    // Only 'var' allows reassigning, but redeclaring is always possible.

    TEST_CASE("A 'let' statement binds an initialized value to a name", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let message: String := "value";

    assert message == "value";
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE("A 'let' statement must have an initializer", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let message: String;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                 test::error(ast::diagnostics::UninitializedConstant, 3, 5)
             }
            }
        );
    }

    TEST_CASE("A 'let' statement type expression must evaluate to a type", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let message: 12 := 42;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(
                 cet::diagnostics::UnexpectedType,
                 3,
                 18,
                 test::parameters(std::string {"'Size'"}, std::string {"'Type'"})
             )}
            }
        );
    }

    TEST_CASE(
        "Writing to a name declared by a 'let' statement is not allowed",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    let value: Size := 12;

    value := 42;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(cet::diagnostics::StoreToNonVariable, 5, 5)}
            }
        );
    }

    TEST_CASE(
        "A 'var' statement binds an initialized value to a name and can be changed "
        "afterwards",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    var value: Size := 1;
    value := value + 2;

    assert value == 3;
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE(
        "A 'var' statement without initializer uses the default value",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    var value: Size;
    value := value + 2;

    assert value == 2;
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }
}
