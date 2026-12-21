#include "SourceTest.h"

#include <algorithm>
#include <ranges>
#include <stdexcept>
#include <vector>

#include <boost/locale.hpp>
#include <catch2/catch_test_macros.hpp>

#include "ance/core/Context.h"
#include "ance/core/Reporter.h"

#include "ance/sources/SourceTree.h"

#include "ance/cet/Diagnostics.h"

#include "ance/build/Compiler.h"

#include "TemporaryDirectory.h"

namespace
{
    class TestProject
    {
      public:
        TestProject() = default;

        TestProject(TestProject const&)            = delete;
        TestProject& operator=(TestProject const&) = delete;

        [[nodiscard]] std::filesystem::path const& root() const
        {
            return directory_.root();
        }

        void addSource(
            std::filesystem::path const& relative_path,
            std::string_view const       content
        )
        {
            std::filesystem::path const normalized_path =
                relative_path.lexically_normal();

            if (std::ranges::find(source_paths_, normalized_path) != source_paths_.end())
                throw std::invalid_argument(
                    "Duplicate test source path: " + normalized_path.generic_string()
                );

            directory_.writeFile(normalized_path, content);
            source_paths_.push_back(normalized_path);
        }

      private:
        ance::test::TemporaryDirectory     directory_;
        std::vector<std::filesystem::path> source_paths_;
    };

    class Diagnostics final : public ance::core::DiagnosticSink
    {
      public:
        void receiveDiagnostic(ance::core::Diagnostic const& diagnostic) override
        {
            messages.push_back(diagnostic);
        }

        void receiveSummary(ance::core::DiagnosticSummary const&) override {}

        std::vector<ance::core::Diagnostic> messages;
    };

    ance::test::ExpectedOutput expectedDiagnostic(
        ance::core::DiagnosticLevel const                    level,
        ance::core::DiagnosticDefinition const               diagnostic,
        ance::test::SourceLocation                           location,
        std::vector<ance::test::ExpectedDiagnosticParameter> parameters
    )
    {
        return {
            .level      = level,
            .diagnostic = diagnostic,
            .parameters = std::move(parameters),
            .location   = std::move(location),
        };
    }
}

ance::test::SourceLocation ance::test::SourceLocation::inProject()
{
    return {};
}

ance::test::SourceLocation ance::test::SourceLocation::inCore()
{
    return {.core = true};
}

ance::test::SourceLocation ance::test::SourceLocation::inFile(
    std::filesystem::path const& path
)
{
    return {.relative_path = path};
}

ance::test::SourceLocation ance::test::SourceLocation::inPosition(
    std::filesystem::path const& path,
    size_t                       line,
    size_t                       column
)
{
    return {.relative_path = path, .line = line, .column = column};
}

bool ance::test::SourceLocation::matches(
    core::Location const&      actual,
    sources::SourceTree const& source_tree
) const
{
    if (actual.isNowhere()) return false;
    if (actual.isProject()) return *this == inProject();
    if (actual.isCore()) return *this == inCore();

    auto const& path = source_tree.getFile(actual.fileIndex()).getRelativePath();
    if (actual.isFile()) return *this == inFile(path);

    return *this == inPosition(path, actual.line(), actual.column());
}

bool ance::test::ExpectedDiagnosticAnnotation::matchesParameters(
    std::vector<std::any> const& actual
) const
{
    if (!parameters) return true;

    return std::ranges::equal(*parameters, actual, &ExpectedDiagnosticParameter::matches);
}

bool ance::test::ExpectedDiagnosticAnnotation::matches(
    core::DiagnosticAnnotation const& actual,
    sources::SourceTree const&        source_tree
) const
{
    if (content && *content != actual.message) return false;
    if (!matchesParameters(actual.parameters)) return false;

    if (!location.hasValue()) return actual.location.isNowhere();

    return location.value().matches(actual.location, source_tree);
}

bool ance::test::ExpectedOutput::matches(
    core::Diagnostic const&    actual,
    sources::SourceTree const& source_tree
) const
{
    if (diagnostic.id.empty()) return false;
    if (diagnostic.id != actual.id) return false;
    if (level != actual.level) return false;
    if (actual.annotations.empty()) return false;

    ExpectedDiagnosticAnnotation const primary {
        .parameters = parameters,
        .content    = content,
        .location   = location
    };
    if (!primary.matches(actual.annotations.front(), source_tree)) return false;

    return std::ranges::equal(
        annotations,
        actual.annotations | std::views::drop(1),
        std::bind_back(&ExpectedDiagnosticAnnotation::matches, std::cref(source_tree))
    );
}

ance::test::ExpectedOutput ance::test::log(std::string message)
{
    return {
        .level      = core::DiagnosticLevel::INFO,
        .diagnostic = cet::diagnostics::Log,
        .parameters = parameters(std::move(message)),
    };
}

ance::test::ExpectedOutput ance::test::error(
    core::DiagnosticDefinition const         diagnostic,
    size_t const                             line,
    size_t const                             column,
    std::vector<ExpectedDiagnosticParameter> parameters
)
{
    return error(
        diagnostic,
        SourceLocation::inPosition(MAIN_SOURCE_FILE, line, column),
        std::move(parameters)
    );
}

ance::test::ExpectedOutput ance::test::error(
    core::DiagnosticDefinition const         diagnostic,
    SourceLocation                           location,
    std::vector<ExpectedDiagnosticParameter> parameters
)
{
    return expectedDiagnostic(
        core::DiagnosticLevel::ERROR,
        diagnostic,
        std::move(location),
        std::move(parameters)
    );
}

ance::test::ExpectedOutput ance::test::warning(
    core::DiagnosticDefinition const         diagnostic,
    size_t const                             line,
    size_t const                             column,
    std::vector<ExpectedDiagnosticParameter> parameters
)
{
    return warning(
        diagnostic,
        SourceLocation::inPosition(MAIN_SOURCE_FILE, line, column),
        std::move(parameters)
    );
}

ance::test::ExpectedOutput ance::test::warning(
    core::DiagnosticDefinition const         diagnostic,
    SourceLocation                           location,
    std::vector<ExpectedDiagnosticParameter> parameters
)
{
    return expectedDiagnostic(
        core::DiagnosticLevel::WARNING,
        diagnostic,
        std::move(location),
        std::move(parameters)
    );
}

std::ostream& ance::test::operator<<(std::ostream& out, ExpectedOutput const& output)
{
    out << "ExpectedOutput{level=";

    switch (output.level)
    {
        case core::DiagnosticLevel::TRACE:
            out << "TRACE";
            break;
        case core::DiagnosticLevel::INFO:
            out << "INFO";
            break;
        case core::DiagnosticLevel::WARNING:
            out << "WARNING";
            break;
        case core::DiagnosticLevel::ERROR:
            out << "ERROR";
            break;
    }

    out << ", id=\"" << output.diagnostic.id << "\"";
    if (output.content) out << ", content=\"" << *output.content << "\"";

    if (output.location.hasValue())
    {
        out << ", location=" << output.location.value();
    }

    out << ", annotations=[";
    for (size_t index = 0; index < output.annotations.size(); index++)
    {
        if (index > 0) out << ", ";
        out << output.annotations[index];
    }
    out << "]}";

    return out;
}

std::ostream& ance::test::operator<<(
    std::ostream&                       out,
    ExpectedDiagnosticAnnotation const& annotation
)
{
    out << "Annotation{";
    if (annotation.content) out << "content=\"" << *annotation.content << "\"";
    if (annotation.location.hasValue())
        out << ", location=" << annotation.location.value();
    return out << "}";
}

std::ostream& ance::test::operator<<(std::ostream& out, SourceLocation const& location)
{
    out << "SourceLocation{";
    if (location.core) out << "core";

    if (location.relative_path.hasValue())
    {
        out << "path=\"" << location.relative_path.value().generic_string() << "\"";

        if (location.line.hasValue() || location.column.hasValue())
        {
            out << ", ";
        }
    }

    if (location.line.hasValue())
    {
        out << "line=" << location.line.value();

        if (location.column.hasValue())
        {
            out << ", ";
        }
    }

    if (location.column.hasValue())
    {
        out << "column=" << location.column.value();
    }

    out << "}";

    return out;
}

void ance::test::checkSource(SourceTest const& test)
{
    TestProject project;
    project.addSource(MAIN_SOURCE_FILE, test.source);

    for (auto const& [relative_path, content] : test.additional_sources)
        project.addSource(relative_path, content);

    static bool const locale_initialized = [] {
        boost::locale::generator const generator;
        std::locale::global(generator(""));
        return true;
    }();
    (void) locale_initialized;

    sources::SourceTree source_tree(project.root());
    Diagnostics         diagnostics;
    core::Reporter      reporter(
        diagnostics,
        {.trace_enabled = false, .warning_as_error = false}
    );
    core::Context   context(project.root() / "bld" / "dbg");
    build::Compiler compiler(source_tree, reporter, context);
    bool const      success = compiler.compile(MAIN_SOURCE_FILE);

    CHECK(success == (test.expected_compilation == Compilation::SUCCESS));
    REQUIRE(diagnostics.messages.size() == test.expected_output.size());

    for (auto const& [expected, actual] :
         std::views::zip(test.expected_output, diagnostics.messages))
    {
        INFO("Expected diagnostic: " << expected);
        INFO("Actual ID: " << actual.id);

        if (!actual.annotations.empty())
        {
            INFO("Actual message: " << actual.annotations.front().message);
        }

        CHECK(expected.matches(actual, source_tree));
    }
}
