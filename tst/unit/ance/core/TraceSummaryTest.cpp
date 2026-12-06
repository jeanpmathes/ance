#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "ance/core/Identifier.h"
#include "ance/core/Location.h"
#include "ance/core/Reporter.h"
#include "ance/core/TraceSummary.h"

namespace ance::core
{
    namespace
    {
        std::string format(TraceSummary const& summary)
        {
            std::ostringstream stream;
            stream << summary;
            return stream.str();
        }
    }

    static_assert(DiagnosticParameter<TraceSummary>);

    TEST_CASE("A summary without properties prints only its name", "[unit]")
    {
        TraceSummary const summary("Store");

        CHECK(summary.name() == "Store");
        CHECK(summary.properties().empty());
        CHECK(format(summary) == "Store");
    }

    TEST_CASE("Properties preserve insertion order and format typed values", "[unit]")
    {
        Identifier const identifier = Identifier::make("count", Location::nowhere());

        TraceSummary summary("Bind");
        summary.add("name", std::string("value"));
        summary.add("label", "local");
        summary.add("identifier", identifier);
        summary.add("index", size_t {42});
        summary.add("enabled", true);
        summary.add("disabled", false);

        CHECK(
            format(summary)
            == "Bind {name=value, label=local, identifier='count', index=42, "
               "enabled=true, disabled=false}"
        );
    }

    TEST_CASE("Null values and null string pointers print as null", "[unit]")
    {
        char const* const null_text = nullptr;

        TraceSummary summary("SwitchCase");
        summary.add("pattern", nullptr);
        summary.add("label", null_text);

        CHECK(format(summary) == "SwitchCase {pattern=null, label=null}");
    }

    TEST_CASE("String values containing delimiters are quoted and escaped", "[unit]")
    {
        TraceSummary summary("StringLiteral");
        summary.add("value", std::string("a}, b={\"c\"}"));

        CHECK(format(summary) == R"(StringLiteral {value="a}, b={\"c\"}"})");
    }

    TEST_CASE("Empty string values are quoted", "[unit]")
    {
        TraceSummary summary("StringLiteral");
        summary.add("value", std::string());

        CHECK(format(summary) == R"(StringLiteral {value=""})");
    }

    TEST_CASE("Nested summaries format inline", "[unit]")
    {
        TraceSummary parameter("Parameter");
        parameter.add("identifier", "x");

        TraceSummary function("Function");
        function.add("first", parameter);

        CHECK(format(function) == "Function {first=Parameter {identifier=x}}");
    }

    TEST_CASE("List properties format elements inside braces", "[unit]")
    {
        std::vector<std::string> const empty_list;
        std::vector<size_t> const      indices {1, 2, 3};

        TraceSummary summary("Call");
        summary.addList("empty", empty_list);
        summary.addList("arguments", indices);

        CHECK(format(summary) == "Call {empty={}, arguments={1, 2, 3}}");
    }

    TEST_CASE("Summaries compare equal when name and properties match", "[unit]")
    {
        TraceSummary first("Store");
        first.add("target", "t\"0\"");

        TraceSummary second("Store");
        second.add("target", "t\"0\"");

        TraceSummary different_value("Store");
        different_value.add("target", "t\"1\"");

        TraceSummary different_name("Load");
        different_name.add("target", "t\"0\"");

        CHECK(first == second);
        CHECK_FALSE(first == different_value);
        CHECK_FALSE(first == different_name);
    }
}
