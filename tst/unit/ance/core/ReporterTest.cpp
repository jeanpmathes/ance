#include <iomanip>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>

#include "SourceTest.h"
#include "ance/core/Diagnostic.h"
#include "ance/core/Reporter.h"

namespace ance::core
{
    namespace
    {
        constexpr DiagnosticDefinition TestDiagnostic {"test-diagnostic"};

        template<typename T>
        concept DiagnosticInsertion =
            requires(Reporter::MessageBuilder& builder, T const& value) {
                builder << value;
            };

        struct StreamableValue
        {
            friend std::ostream& operator<<(std::ostream& output, StreamableValue const&)
            {
                return output << "value";
            }
        };

        struct BooleanConversion
        {
            operator bool() const
            {
                return true;
            }
        };

        struct AnnotationConversion
        {
            operator Reporter::Annotation() const
            {
                return Reporter::Annotation(Location::nowhere());
            }
        };

        struct LabelConversion
        {
            operator Reporter::Label() const
            {
                return {};
            }
        };

        struct Snapshot
        {
            static constexpr bool diagnostic_parameter = true;

            int value;

            bool operator==(Snapshot const&) const = default;

            friend std::ostream& operator<<(
                std::ostream&   output,
                Snapshot const& snapshot
            )
            {
                return output << snapshot.value;
            }
        };

        class TestDiagnosticsSink final : public DiagnosticSink
        {
          public:
            void receiveDiagnostic(Diagnostic const& diagnostic) override
            {
                messages.push_back(diagnostic);
            }

            void receiveSummary(DiagnosticSummary const& summary) override
            {
                summaries.push_back(summary);
            }

            std::vector<Diagnostic>        messages;
            std::vector<DiagnosticSummary> summaries;
        };
    }

    TEMPLATE_TEST_CASE(
        "Diagnostics reject formatting manipulators",
        "[unit]",
        decltype(std::hex),
        decltype(std::endl<char, std::char_traits<char>>),
        decltype(std::setw(0)),
        decltype(std::setprecision(0)),
        decltype(std::setfill(' ')),
        decltype(std::quoted("text"))
    )
    {
        STATIC_REQUIRE_FALSE(DiagnosticInsertion<TestType>);
    }

    TEMPLATE_TEST_CASE(
        "Diagnostics reject types without explicit support",
        "[unit]",
        StreamableValue,
        BooleanConversion,
        AnnotationConversion,
        LabelConversion,
        int*
    )
    {
        STATIC_REQUIRE_FALSE(DiagnosticInsertion<TestType>);
    }

    TEST_CASE("Diagnostic snapshots retain their type and value", "[unit]")
    {
        TestDiagnosticsSink diagnostics;
        Reporter            reporter(
            diagnostics,
            {.trace_enabled = false, .warning_as_error = false}
        );
        Snapshot snapshot {.value = 7};

        reporter.info(TestDiagnostic, Location::nowhere()) << snapshot;
        snapshot.value = 9;

        REQUIRE(diagnostics.messages.size() == 1);
        test::ExpectedDiagnosticAnnotation const expected {
            .parameters = test::parameters(Snapshot {.value = 7})
        };

        CHECK(expected.matchesParameters(
            diagnostics.messages.front().annotations.front().parameters
        ));
    }

    TEST_CASE("Diagnostic numbers use decimal notation", "[unit]")
    {
        TestDiagnosticsSink diagnostics;
        Reporter            reporter(
            diagnostics,
            {.trace_enabled = false, .warning_as_error = false}
        );
        signed char const   small_signed   = -12;
        unsigned char const small_unsigned = 65;

        reporter.info(TestDiagnostic, Location::nowhere())
            << small_signed << ' ' << small_unsigned << ' ' << 15 << ' ' << 2.5;

        REQUIRE(diagnostics.messages.size() == 1);
        auto const& primary = diagnostics.messages.front().annotations.front();
        test::ExpectedDiagnosticAnnotation const expected {
            .parameters = test::parameters(small_signed, small_unsigned, 15, 2.5)
        };

        CHECK(primary.message == "-12 65 15 2.5");
        CHECK(expected.matchesParameters(primary.parameters));
    }

    TEST_CASE(
        "Diagnostic parameters preserve types and belong to their annotation",
        "[unit]"
    )
    {
        TestDiagnosticsSink diagnostics;
        Reporter            reporter(
            diagnostics,
            {.trace_enabled = false, .warning_as_error = false}
        );
        constexpr DiagnosticDefinition definition {"test-values"};
        std::string                    text  = "temporary";
        constexpr size_t               count = 15;

        reporter.error(definition, Location::project())
            << "Count " << count << ' ' << std::string_view(text) << Reporter::Label()
            << "label " << true << Reporter::Annotation(Location::nowhere()) << "Context "
            << std::string("detail");
        text = "changed";

        REQUIRE(diagnostics.messages.size() == 1);
        auto const& diagnostic = diagnostics.messages.front();
        REQUIRE(diagnostic.annotations.size() == 2);

        test::ExpectedDiagnosticAnnotation const primary {
            .parameters = test::parameters(count, std::string("temporary"), true)
        };
        test::ExpectedDiagnosticAnnotation const context {
            .parameters = test::parameters(std::string("detail"))
        };

        CHECK(primary.matchesParameters(diagnostic.annotations[0].parameters));
        CHECK(context.matchesParameters(diagnostic.annotations[1].parameters));
    }

    TEST_CASE(
        "Diagnostics preserve annotation messages and source ranges in order",
        "[unit]"
    )
    {
        TestDiagnosticsSink diagnostics;
        Reporter            reporter(
            diagnostics,
            {.trace_enabled = false, .warning_as_error = false}
        );
        Location const primary(2, 3, 4, 5, 0);
        Location const declaration(8, 9, 8, 12, 1);

        reporter.error(TestDiagnostic, primary)
            << "Cannot resolve name 'x'" << Reporter::Annotation(declaration)
            << "Declared here";

        REQUIRE(diagnostics.messages.size() == 1);
        auto const& annotations = diagnostics.messages.front().annotations;
        REQUIRE(annotations.size() == 2);

        CHECK(annotations[0].message == "Cannot resolve name 'x'");
        CHECK(annotations[0].location == primary);
        CHECK(annotations[1].message == "Declared here");
        CHECK(annotations[1].location == declaration);
    }

    TEST_CASE("Disabled traces do not emit diagnostics", "[unit]")
    {
        TestDiagnosticsSink diagnostics;
        Reporter            reporter(
            diagnostics,
            {.trace_enabled = false, .warning_as_error = false}
        );

        reporter.trace(TestDiagnostic, Location::project()) << "Hidden";

        CHECK(diagnostics.messages.empty());
    }

    TEST_CASE(
        "Warning-as-error affects failure without changing diagnostic severity",
        "[unit]"
    )
    {
        bool warning_as_error = false;
        SECTION("Warnings permit success") {}
        SECTION("Warnings cause failure")
        {
            warning_as_error = true;
        }

        TestDiagnosticsSink diagnostics;
        Reporter            reporter(
            diagnostics,
            {.trace_enabled = false, .warning_as_error = warning_as_error}
        );

        reporter.warning(TestDiagnostic, Location::project()) << "A warning";

        CHECK(reporter.isFailed() == warning_as_error);
        REQUIRE(diagnostics.messages.size() == 1);
        CHECK(diagnostics.messages[0].level == DiagnosticLevel::WARNING);
    }

    TEST_CASE("Reporting starts a fresh diagnostic counting interval", "[unit]")
    {
        TestDiagnosticsSink diagnostics;
        Reporter            reporter(
            diagnostics,
            {.trace_enabled = false, .warning_as_error = false}
        );

        reporter.error(TestDiagnostic, Location::project()) << "First error";
        reporter.warning(TestDiagnostic, Location::nowhere()) << "First warning";
        reporter.report();

        reporter.report();

        REQUIRE(diagnostics.summaries.size() == 2);
        auto const& summary = diagnostics.summaries.back();
        CHECK(summary.errors == 0);
        CHECK(summary.warnings == 0);
        CHECK_FALSE(summary.failed);
    }
}
