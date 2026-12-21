#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <boost/locale.hpp>
#include <catch2/catch_test_macros.hpp>

#include "ance/core/PrintingDiagnosticSink.h"
#include "ance/core/Reporter.h"

#include "ance/sources/SourceTree.h"

#include "ance/cet/Diagnostics.h"

#include "TemporaryDirectory.h"

namespace ance::core
{
    namespace
    {
        class TestSinkWrapper
        {
          public:
            TestSinkWrapper() : sources(directory.root()), sink(sources, output, false)
            {
                boost::locale::generator const generator;
                std::locale::global(generator(""));
            }

            size_t addFile(
                std::string const& contents,
                std::string const& name = "test.ance"
            )
            {
                directory.writeFile(name, contents);
                return sources.addFile(name).index();
            }

            void print(std::vector<DiagnosticAnnotation> annotations)
            {
                sink.receiveDiagnostic(
                    {.id          = "test-error",
                     .level       = DiagnosticLevel::ERROR,
                     .annotations = std::move(annotations)}
                );
            }

            test::TemporaryDirectory directory;
            sources::SourceTree      sources;
            std::ostringstream       output;
            PrintingDiagnosticSink   sink;
        };
    }

    TEST_CASE("Diagnostics print IDs, messages, annotations and a summary", "[unit]")
    {
        TestSinkWrapper printing;
        Reporter        reporter(
            printing.sink,
            {.trace_enabled = false, .warning_as_error = false}
        );

        reporter.error(cet::diagnostics::UnresolvedName, Location::project())
            << "Cannot resolve 'x'" << Reporter::Annotation(Location::nowhere())
            << "Declared here";
        reporter.report();

        CHECK(
            printing.output.str()
            == "ance: error [unresolved-name]: Cannot resolve 'x'\n"
               "  ()\n"
               "  Declared here\n"
               "ance: 1 error, 0 warnings\n"
               "ance: Failed\n"
        );
    }

    TEST_CASE(
        "Underlines account for preserved indentation, tabs and wide Unicode",
        "[unit]"
    )
    {
        TestSinkWrapper printing;
        auto const      file = printing.addFile("\t  名 x;\n");

        printing.print(
            {{.location = Location::simple(1, 6, file),
              .message  = "Unknown x",
              .label    = "declare x"}}
        );

        CHECK(
            printing.output.str()
            == "ance: error [test-error]: Unknown x\n"
               "  in test.ance:1:6\n"
               "   | \n"
               " 1 | ⇥     名 x;\n"
               "   |          ~ declare x\n\n"
        );
    }

    TEST_CASE("Nearby annotations share source lines and preserve marker order", "[unit]")
    {
        TestSinkWrapper printing;
        auto const      file = printing.addFile("before\nabcdef\nafter\n");

        printing.print(
            {{.location = Location(2, 2, 2, 4, file),
              .message  = "Bad use",
              .label    = "change this"},
             {.location = Location(2, 3, 2, 5, file), .message = "declared here"}}
        );

        CHECK(
            printing.output.str()
            == "ance: error [test-error]: Bad use\n"
               "  in test.ance:2:2\n"
               "   | \n"
               " 1 | before\n"
               " 2 | abcdef\n"
               "   |  ~~~ change this\n"
               "   |   ~~~ declared here\n"
               " 3 | after\n\n"
        );
    }

    TEST_CASE("Multiline annotations mark each line and label the final marker", "[unit]")
    {
        TestSinkWrapper printing;
        auto const      file = printing.addFile("before\nabc\ndef\nghi\nafter\n");

        printing.print(
            {{.location = Location(2, 2, 4, 2, file),
              .message  = "Bad range",
              .label    = "ends here"}}
        );

        CHECK(
            printing.output.str()
            == "ance: error [test-error]: Bad range\n"
               "  in test.ance:2:2\n"
               "   | \n"
               " 1 | before\n"
               " 2 | abc\n"
               "   |  ~~\n"
               " 3 | def\n"
               "   | ~~~\n"
               " 4 | ghi\n"
               "   | ~~ ends here\n"
               " 5 | after\n\n"
        );
    }

    TEST_CASE(
        "Excerpts show nine source lines and truncate ten to four plus four",
        "[unit]"
    )
    {
        TestSinkWrapper printing;
        size_t          count = 9;
        SECTION("Nine source lines") {}
        SECTION("Ten source lines")
        {
            count = 10;
        }
        std::string source;
        for (size_t line = 1; line <= count; line++)
            source += std::to_string(line) + '\n';
        auto const file = printing.addFile(source);

        printing.print(
            {{.location = Location(1, 1, count, 1, file),
              .message  = "Long range",
              .label    = "end"}}
        );

        auto const result = printing.output.str();
        CHECK((result.find("| ...\n") != std::string::npos) == (count == 10));
        CHECK((result.find("| 5\n") != std::string::npos) == (count == 9));
        CHECK(result.find("~ end\n") != std::string::npos);
        CHECK(result.find(std::to_string(count + 1) + " |") == std::string::npos);
    }

    TEST_CASE(
        "Merged excerpts split when an annotation endpoint would be hidden",
        "[unit]"
    )
    {
        TestSinkWrapper printing;
        auto const file = printing.addFile("1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n");

        printing.print(
            {{.location = Location(1, 1, 12, 1, file), .message = "Long range"},
             {.location = Location::simple(6, 1, file), .message = "middle"}}
        );

        CHECK(printing.output.str().find("in test.ance:6:1") != std::string::npos);
        CHECK(printing.output.str().find("6 | 6\n") != std::string::npos);
        CHECK(printing.output.str().find("~ middle\n") != std::string::npos);
    }

    TEST_CASE("An annotation can bridge earlier excerpts", "[unit]")
    {
        TestSinkWrapper printing;
        auto const      file = printing.addFile("1\n2\n3\n4\n5\n6\n7\n8\n9\n");

        printing.print(
            {{.location = Location::simple(2, 1, file), .message = "Heading"},
             {.location = Location::simple(8, 1, file), .message = "last"},
             {.location = Location::simple(5, 1, file), .message = "middle"}}
        );

        auto const result   = printing.output.str();
        auto const location = result.find("  in ");
        REQUIRE(location != std::string::npos);
        CHECK(result.find("  in ", location + 1) == std::string::npos);
        CHECK(result.find("~ last\n") != std::string::npos);
        CHECK(result.find("~ middle\n") != std::string::npos);
    }

    TEST_CASE("Different files have separate excerpts", "[unit]")
    {
        TestSinkWrapper printing;
        auto const      first  = printing.addFile("first\n");
        auto const      second = printing.addFile("second\n", "second.ance");

        printing.print(
            {{.location = Location::simple(1, 1, first), .message = "Heading"},
             {.location = Location::simple(1, 1, second), .message = "other file"}}
        );

        CHECK(printing.output.str().find("in second.ance:1:1") != std::string::npos);
        CHECK(printing.output.str().find("~ other file") != std::string::npos);
    }

    TEST_CASE("Labels without source underlines remain visible", "[unit]")
    {
        TestSinkWrapper printing;
        auto const      file     = printing.addFile("");
        Location        location = Location::nowhere();
        SECTION("Absent location") {}
        SECTION("Project location")
        {
            location = Location::project();
        }
        SECTION("Whole file")
        {
            location = Location::file(file);
        }
        SECTION("Empty file")
        {
            location = Location::simple(1, 1, file);
        }

        printing.print(
            {{.location = location, .message = "Heading", .label = "helpful label"}}
        );

        CHECK(printing.output.str().find("  helpful label\n") != std::string::npos);
        CHECK(printing.output.str().find(" | ") == std::string::npos);
    }

    TEST_CASE(
        "End-of-file diagnostics show preceding source without the artificial line",
        "[unit]"
    )
    {
        TestSinkWrapper printing;
        auto const      file = printing.addFile("first\nlast\n");

        printing.print(
            {{.location = Location::simple(3, 1, file),
              .message  = "Missing token",
              .label    = "add closing bracket"}}
        );

        CHECK(
            printing.output.str()
            == "ance: error [test-error]: Missing token\n"
               "  in test.ance:3:1\n"
               "   | \n"
               " 2 | last\n"
               "  add closing bracket\n\n"
        );
    }
}
