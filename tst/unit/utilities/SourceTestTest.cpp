#include <catch2/catch_test_macros.hpp>

#include "ance/sources/SourceTree.h"

#include "ance/cet/Diagnostics.h"

#include "SourceTest.h"
#include "TemporaryDirectory.h"

namespace ance::test
{
    TEST_CASE("Parameter assertion checks type, value and order of parameters", "[unit]")
    {
        constexpr size_t             count = 3;
        std::string const            name  = "name";
        std::vector<std::any> const  actual {name, count};
        ExpectedDiagnosticAnnotation expected {.parameters = parameters(name, count)};

        CHECK(expected.matchesParameters(actual));

        SECTION("Parameter types must match")
        {
            constexpr int wrong_type = 3;
            expected.parameters      = parameters(name, wrong_type);
        }
        SECTION("Parameter values must match")
        {
            expected.parameters = parameters(std::string {"other"}, count);
        }
        SECTION("Parameter order must match")
        {
            expected.parameters = parameters(count, name);
        }
        SECTION("Missing parameters do not match")
        {
            expected.parameters = parameters(name);
        }
        SECTION("Extra parameters do not match")
        {
            expected.parameters = parameters(name, count, true);
        }

        CHECK_FALSE(expected.matchesParameters(actual));
    }

    TEST_CASE("Parameter assertion checks identifiers by text, not location", "[unit]")
    {
        core::Identifier const actual =
            core::Identifier::make("x", core::Location::simple(3, 4, 0));
        ExpectedDiagnosticAnnotation const same_name {
            .parameters =
                parameters(core::Identifier::make("x", core::Location::nowhere()))
        };
        ExpectedDiagnosticAnnotation const different_name {
            .parameters =
                parameters(core::Identifier::make("y", core::Location::nowhere()))
        };

        CHECK(same_name.matchesParameters({actual}));
        CHECK_FALSE(different_name.matchesParameters({actual}));
    }

    TEST_CASE("Diagnostic assertions can omit wording", "[unit]")
    {
        TemporaryDirectory     directory;
        sources::SourceTree    source_tree(directory.root());
        core::Diagnostic const diagnostic {
            .id          = std::string {cet::diagnostics::UnresolvedName.id},
            .level       = core::DiagnosticLevel::ERROR,
            .annotations = {
                {.location   = core::Location::nowhere(),
                 .message    = "Some wording",
                 .parameters = {std::string {"x"}}}
            }
        };
        ExpectedOutput expected {
            .level      = core::DiagnosticLevel::ERROR,
            .diagnostic = cet::diagnostics::UnresolvedName
        };

        CHECK(expected.matches(diagnostic, source_tree));

        SECTION("Supplied wording must match")
        {
            expected.content = "Different wording";
        }
        SECTION("An explicitly empty parameter list requires no parameters")
        {
            expected.parameters = parameters();
        }
        SECTION("IDs must match")
        {
            expected.diagnostic = cet::diagnostics::UnexpectedType;
        }
        SECTION("Absent source locations differ from the project location")
        {
            expected.location = SourceLocation::inProject();
        }

        CHECK_FALSE(expected.matches(diagnostic, source_tree));
    }

    TEST_CASE("Diagnostic assertions check annotations in order", "[unit]")
    {
        TemporaryDirectory  directory;
        sources::SourceTree source_tree(directory.root());
        core::Diagnostic    diagnostic {
               .id          = std::string {cet::diagnostics::UnresolvedName.id},
               .level       = core::DiagnosticLevel::ERROR,
               .annotations = {
                {.location   = core::Location::nowhere(),
                    .message    = "Primary",
                    .parameters = {std::string {"primary"}}},
                {.location   = core::Location::nowhere(),
                    .message    = "Context",
                    .parameters = {std::string {"context"}}}
            }
        };
        ExpectedOutput const expected {
            .level       = core::DiagnosticLevel::ERROR,
            .diagnostic  = cet::diagnostics::UnresolvedName,
            .parameters  = parameters(std::string {"primary"}),
            .annotations = {{.parameters = parameters(std::string {"context"})}}
        };

        CHECK(expected.matches(diagnostic, source_tree));

        SECTION("Annotation parameters are checked independently")
        {
            diagnostic.annotations[1].parameters = {std::string {"wrong"}};
        }
        SECTION("Annotation order matters")
        {
            std::swap(diagnostic.annotations[0], diagnostic.annotations[1]);
        }
        SECTION("Annotation count must match")
        {
            diagnostic.annotations.pop_back();
        }

        CHECK_FALSE(expected.matches(diagnostic, source_tree));
    }

    TEST_CASE("Diagnostic assertions check each annotation location", "[unit]")
    {
        TemporaryDirectory directory;
        directory.writeFile("test.ance", "name\ncontext\n");
        sources::SourceTree    source_tree(directory.root());
        auto const&            source_file = source_tree.addFile("test.ance");
        core::Diagnostic const diagnostic {
            .id          = std::string {cet::diagnostics::UnresolvedName.id},
            .level       = core::DiagnosticLevel::ERROR,
            .annotations = {
                {.location = core::Location::simple(1, 1, source_file.index()),
                 .message  = "Primary"},
                {.location = core::Location::simple(2, 1, source_file.index()),
                 .message  = "Context"}
            }
        };
        ExpectedOutput expected {
            .level       = core::DiagnosticLevel::ERROR,
            .diagnostic  = cet::diagnostics::UnresolvedName,
            .location    = SourceLocation::inPosition("test.ance", 1, 1),
            .annotations = {{.location = SourceLocation::inPosition("test.ance", 2, 1)}}
        };

        CHECK(expected.matches(diagnostic, source_tree));

        SECTION("Primary locations must match")
        {
            expected.location = SourceLocation::inPosition("test.ance", 2, 1);
        }
        SECTION("Contextual locations must match")
        {
            expected.annotations.front().location =
                SourceLocation::inPosition("test.ance", 1, 1);
        }

        CHECK_FALSE(expected.matches(diagnostic, source_tree));
    }
}
