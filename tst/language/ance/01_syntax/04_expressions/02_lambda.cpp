#include <catch2/catch_test_macros.hpp>

#include "ance/bbt/Diagnostics.h"

#include "ance/cet/Diagnostics.h"

#include "SourceTest.h"

namespace ance
{
    // Lambda expression can be used to create functions. Lambdas do not support any
    // capture of names of ordered scopes.
    //
    // A lambda can optionally be given a name. The name does not bind anything in any
    // scope. Lambdas without a name get a generated name.
    //
    // Lambda expressions support two declaration styles, one with an expression, the other
    // with statements. In the case of expressions, the result of the expression is also
    // the return value.
    //
    // All lambdas have a return type, but it is possible to omit its declaration.
    // In that case, the return type is 'Unit'.
    //
    // Lambdas can declare zero or more parameters, which become names bound in the
    // local function scope. As the function scope is a local scope, name hiding is
    // allowed in functions as well but causes a warning.

    TEST_CASE(
        "A lambda expression with an expression body can be called and returns a value",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    assert (\(x: Size): Size => x * 2)(21) == 42;
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE(
        "A lambda expression with a statement body can be called and returns a value",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    let f: Function := \(x: Size): Size { return x * 2; };
    assert f(21) == 42;
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE("An empty lambda expression is valid", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    assert typeof(\() {}) == Function;
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE(
        "A lambda expression without a declared return type can be called and returns no "
        "the unit value",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    let f: Function := \(x: Size) { assert x == 5; };
    let result: Unit := f(5);
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE(
        "A lambda expression cannot access names from the surrounding scope",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    let value: Size := 5;
    let f: Function := \(x: Size) { assert value == 5; };
    f(1);
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(
                 cet::diagnostics::UnresolvedName,
                 4,
                 44,
                 test::parameters(
                     core::Identifier::make("value", core::Location::nowhere())
                 )
             )}
            }
        );
    }

    TEST_CASE(
        "Calling a lambda with the wrong number of arguments is not alowed",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    let f: Function := \(x: Size): Size => x;
    assert f(1, 2) == 1;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(
                 cet::diagnostics::WrongArgumentCount,
                 4,
                 12,
                 test::parameters(std::string {"'Lambda'0'"}, size_t {1}, size_t {2})
             )}
            }
        );
    }

    TEST_CASE(
        "Calling a lambda with an argument of the wrong type is not allowed",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    let f: Function := \(x: Size): Size => x;
    assert f(true) == 1;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(
                 cet::diagnostics::UnexpectedType,
                 4,
                 14,
                 test::parameters(std::string {"'Bool'"}, std::string {"'Size'"})
             )}
            }
        );
    }

    TEST_CASE(
        "A lambda parameter's type expression must evaluate to a type",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    let f: Function := \(x: 5): Size => x;
    assert f(1) == 1;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(
                 cet::diagnostics::UnexpectedType,
                 3,
                 29,
                 test::parameters(std::string {"'Size'"}, std::string {"'Type'"})
             )}
            }
        );
    }

    TEST_CASE("A lambda's return type expression must evaluate to a type", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let f: Function := \(x: Size): true => x;
    assert f(1) == 1;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(
                 cet::diagnostics::UnexpectedType,
                 3,
                 36,
                 test::parameters(std::string {"'Bool'"}, std::string {"'Type'"})
             )}
            }
        );
    }

    TEST_CASE("A lambda parameter cannot be assigned to", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let f: Function := \(x: Size): Size { x := 1; return x; };
    assert f(5) == 1;
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                 test::error(cet::diagnostics::StoreToNonVariable, 3, 43)
             }
            }
        );
    }

    TEST_CASE(
        "A 'break' statement in a lambda's body outside of a loop is not allowed",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    loop
    {
        let f: Function := \(x: Size) { break; };
        f(1);
    }
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {test::error(bbt::diagnostics::BreakOutsideLoop, 5, 41)}
            }
        );
    }

    TEST_CASE(
        "A lambda parameter that hides an earlier parameter with the same name causes a "
        "warning",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    let f: Function := \(x: Size, x: Size): Size => x;
    assert f(1, 2) == 2;
}
)ance",

                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {
                    {.level      = core::DiagnosticLevel::WARNING,
                          .diagnostic = cet::diagnostics::ParameterHidesParameter,
                          .parameters = test::parameters(
                         core::Identifier::make("x", core::Location::nowhere())
                     ),
                          .location =
                              test::SourceLocation::inPosition(test::MAIN_SOURCE_FILE, 3, 35),
                          .annotations = {
                         {.parameters = test::parameters(
                              core::Identifier::make("x", core::Location::nowhere())
                          ),
                               .location = test::SourceLocation::
                                   inPosition(test::MAIN_SOURCE_FILE, 3, 26)}
                     }}
                }
            }
        );
    }

    TEST_CASE(
        "A lambda expression with a statement body can be invoked inline",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    assert (\(x: Size): Size { return x * 2; })(21) == 42;
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE(
        "A lambda expression with a statement body can be invoked inline without "
        "parentheses",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    assert \(x: Size): Size { return x * 2; }(21) == 42;
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE(
        "A lambda expression with a statement body can be invoked inline as a statement",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    \() { log1str("OK"); }();
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS,
             .expected_output      = {test::log("OK")}}
        );
    }

    TEST_CASE(
        "A named lambda expression with a statement body can be called",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    let f: Function := \double[](x: Size): Size { return x * 2; };
    assert f(21) == 42;
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE(
        "A named lambda expression with an expression body can be called",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    assert (\double(x: Size): Size => x * 2)(21) == 42;
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE("The name of a named lambda is the name of its function", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let f: Function := \identity(x: Size): Size => x;
    assert f(1, 2) == 1;
}
)ance",

             .expected_compilation = test::Compilation::FAILURE,
             .expected_output      = {test::error(
                 cet::diagnostics::WrongArgumentCount,
                 4,
                 12,
                 test::parameters(std::string {"'identity'"}, size_t {1}, size_t {2})
             )}}
        );
    }

    TEST_CASE("Multiple lambdas can have the same name", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let a: Function := \f(): Size => 1;
    let b: Function := \f(): Size => 2;
    assert a() == 1;
    assert b() == 2;
}
)ance",

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE("A lambda can have the same name as a declared function", "[language]")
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
public f () : Size
{
    return 1;
}

public g () : Size
{
    let other: Function := \f(): Size => 2;
    return other();
}

do
{
    assert f() == 1;
    assert g() == 2;
}
)ance",
             }},

             .expected_compilation = test::Compilation::SUCCESS}
        );
    }

    TEST_CASE("The name of a named lambda is not bound in any scope", "[language]")
    {
        test::checkSource(
            {.source = R"ance(
{
    let f: Function := \identity(x: Size): Size => x;
    assert identity(1) == 1;
}
)ance",

             .expected_compilation = test::Compilation::FAILURE,
             .expected_output      = {test::error(
                 cet::diagnostics::UnresolvedName,
                 4,
                 12,
                 test::parameters(
                     core::Identifier::make("identity", core::Location::nowhere())
                 )
             )}}
        );
    }

    TEST_CASE(
        "Lambdas with a non-'Unit' return type require a return statement",
        "[language]"
    )
    {
        test::checkSource(
            {.source = R"ance(
{
    let f: Function := \() : Size { let value: Size := 42; };
}
)ance",

                .expected_compilation = test::Compilation::FAILURE,
                .expected_output      = {
                 test::error(cet::diagnostics::MissingReturnValue, 3, 24)
             }
            }
        );
    }
}
