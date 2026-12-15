#include <catch2/catch_test_macros.hpp>

#include "ance/cet/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    // In unordered scopes, name declarations can be used to bind names.
    // These declarations have an access modifier, a type and optionally an initializer.
    // If no initializer is provided, the default value of the given type is used.
    // The initializer can be any expression but cannot access the name that is being declared.

    TEST_CASE("A name declaration binds an initialized value to a name", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    include("declaration.nc", here);

    assert value == 42;
}
)ance",

                .additional_sources = {{
                    .relative_path = "declaration.nc",
                    .content       = R"ance(
public value: Size := 42;
)ance",
                }},

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE(
        "A name declaration's initializer must match the declared type",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    include("declaration.nc", here);
}
)ance",

                .additional_sources = {{
                    .relative_path = "declaration.nc",
                    .content       = R"ance(
public value: Size := true;
)ance",
                }},

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(
                 cet::diagnostics::UnexpectedType,
                 test::SourceLocation::inPosition("declaration.nc", 2, 1),
                 test::parameters(std::string {"'Bool'"}, std::string {"'Size'"})
             )}
            }
        );
    }

    TEST_CASE(
        "A name declaration without an initializer uses the default value",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    include("declaration.nc", here);

    assert value == 0;
}
)ance",

                .additional_sources = {{
                    .relative_path = "declaration.nc",
                    .content       = R"ance(
public value: Size;
)ance",
                }},

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE("A name declaration's initializer can be any expression", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    include("declaration.nc", here);

    assert value == 52;
}
)ance",

                .additional_sources = {{
                    .relative_path = "declaration.nc",
                    .content       = R"ance(
public compute () : Size
{
    return 6 * 7;
}

public value: Size := compute() + 10;
)ance",
                }},

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE("A name declared in an unordered scope cannot be assigned to", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    include("declaration.nc", here);

    value := 2;
}
)ance",

                .additional_sources = {{
                    .relative_path = "declaration.nc",
                    .content       = R"ance(
public value: Size := 1;
)ance",
                }},

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(cet::diagnostics::StoreToNonVariable, 5, 5)}
            }
        );
    }

    TEST_CASE(
        "A name declaration's initializer cannot access the name being declared",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    include("declaration.nc", here);
}
)ance",

                .additional_sources = {{
                    .relative_path = "declaration.nc",
                    .content       = R"ance(
public value: Size := value;
)ance",
                }},

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(
                 cet::diagnostics::UnresolvedName,
                 test::SourceLocation::inPosition("declaration.nc", 2, 23),
                 test::parameters(
                     core::Identifier::make("value", core::Location::nowhere())
                 )
             )}
            }
        );
    }

    TEST_CASE(
        "A name declaration's type expression must evaluate to a type",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    include("declaration.nc", here);
}
)ance",

                .additional_sources = {{
                    .relative_path = "declaration.nc",
                    .content       = R"ance(
public value: 12 := 42;
)ance",
                }},

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(
                 cet::diagnostics::UnexpectedType,
                 test::SourceLocation::inPosition("declaration.nc", 2, 15),
                 test::parameters(std::string {"'Size'"}, std::string {"'Type'"})
             )}
            }
        );
    }
}
