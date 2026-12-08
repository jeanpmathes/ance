#include <catch2/catch_test_macros.hpp>

#include "SourceTest.h"

namespace ance
{
    // A variety of operators are supported.

    TEST_CASE(
        "Multiplicative operators bind tighter than additive operators",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source               = R"ance(
{
    assert 2 + 3 * 4 == 14;
    assert 2 * 3 + 4 == 10;
    assert 10 - 6 / 2 == 7;
    assert 7 + 8 % 3 == 9;
}
)ance",
                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE(
        "Binary operators of equal precedence group from left to right",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source               = R"ance(
{
    assert 10 - 3 - 2 == 5;
    assert 24 / 4 / 2 == 3;
    assert 2 * 3 % 4 == 2;
}
)ance",
                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE("Parentheses override operator precedence", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source               = R"ance(
{
    assert (2 + 3) * 4 == 20;
    assert 10 - (3 - 2) == 9;
}
)ance",
                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE("Additive operators bind tighter than relational operators", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source               = R"ance(
{
    assert 1 + 1 < 3;
    assert 2 * 3 > 5;
}
)ance",
                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE("Relational operators bind tighter than equality operators", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source               = R"ance(
{
    assert 1 < 2 == 3 < 4;
}
)ance",
                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE("Equality operators bind tighter than 'and'", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source               = R"ance(
{
    assert 1 == 1 and 2 == 2;
}
)ance",
                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE("'and' binds tighter than 'or'", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source               = R"ance(
{
    assert true or false and false;
    assert false and true or true;
}
)ance",
                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE("Prefix operators bind tighter than binary operators", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source               = R"ance(
{
    let value: Single := 1.5s;
    assert -value + 2.0s == 0.5s;

    let negated: Bool := not false and false;
    assert negated == false;
}
)ance",
                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE("Postfix operators bind tighter than prefix operators", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source               = R"ance(
{
    assert not (\(): Bool => false)();

    var values: [Size; 1];
    assert <not> values[0] == <not> 0;
}
)ance",
                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE(
        "The 'else' branch of an 'if' expression extends to the right",
        "[language]"
    )
    {
        test::checkSource(
            test::SourceTest {
                .source               = R"ance(
{
    assert (if true then 1 else 2 + 3) == 1;
}
)ance",
                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }

    TEST_CASE("The expression body of a lambda extends to the right", "[language]")
    {
        test::checkSource(
            test::SourceTest {
                .source               = R"ance(
{
    assert (\(x: Size): Size => x + 1)(1) == 2;
}
)ance",
                .expected_compilation = test::Compilation::SUCCESS,
                .expected_output      = {}
            }
        );
    }
}
