#ifndef ANCE_TST_UTILITIES_SOURCETEST_H
#define ANCE_TST_UTILITIES_SOURCETEST_H

#include <any>
#include <filesystem>
#include <functional>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "ance/utility/Owners.h"

#include "ance/core/Diagnostic.h"
#include "ance/core/Identifier.h"

namespace ance::sources
{
    class SourceTree;
}

namespace ance::test
{
    static constexpr auto MAIN_SOURCE_FILE = "test.ance";

    enum class Compilation
    {
        SUCCESS,
        FAILURE
    };

    struct Source
    {
        std::filesystem::path relative_path;
        std::string           content;
    };

    struct SourceLocation
    {
        utility::Optional<std::filesystem::path> relative_path = std::nullopt;
        utility::Optional<size_t>                line          = std::nullopt;
        utility::Optional<size_t>                column        = std::nullopt;
        bool                                     core          = false;

        static SourceLocation inProject();
        static SourceLocation inCore();
        static SourceLocation inFile(std::filesystem::path const& path);
        static SourceLocation inPosition(
            std::filesystem::path const& path,
            size_t                       line,
            size_t                       column
        );

        /// Check the location's file and position against a compilation's source tree.
        [[nodiscard]] bool matches(
            core::Location const&      actual,
            sources::SourceTree const& source_tree
        ) const;

        bool operator==(SourceLocation const&) const = default;
    };

    /// An expected diagnostic parameter with an exact type and value.
    /// For identifiers, only the text is checked, not the location.
    /// Other parameter values must support equality comparison.
    class ExpectedDiagnosticParameter
    {
      public:
        template<typename T>
        explicit ExpectedDiagnosticParameter(T value)
            : matches_([value = std::move(value)](std::any const& actual) {
                  auto const* typed = std::any_cast<T>(&actual);
                  if (!typed) return false;

                  if constexpr (std::is_same_v<T, core::Identifier>)
                      return typed->text() == value.text();
                  else return *typed == value;
              })
        {}

        [[nodiscard]] bool matches(std::any const& actual) const
        {
            return matches_(actual);
        }

      private:
        std::function<bool(std::any const&)> matches_;
    };

    template<typename... T>
    std::vector<ExpectedDiagnosticParameter> parameters(T... values)
    {
        return {ExpectedDiagnosticParameter(std::move(values))...};
    }

    /// Expected text, parameters and location for one diagnostic annotation.
    /// Omitted text or parameters are not checked; an absent location expects a nowhere location.
    struct ExpectedDiagnosticAnnotation
    {
        std::optional<std::vector<ExpectedDiagnosticParameter>> parameters;
        std::optional<std::string>                              content;
        utility::Optional<SourceLocation>                       location = std::nullopt;

        /// Compare the full ordered parameter list when one is supplied.
        [[nodiscard]] bool matchesParameters(std::vector<std::any> const& actual) const;

        /// Check this annotation's text, parameters and location together.
        [[nodiscard]] bool matches(
            core::DiagnosticAnnotation const& actual,
            sources::SourceTree const&        source_tree
        ) const;
    };

    /// An expected diagnostic, identified by severity and a compiler definition, with its primary and contextual annotations.
    /// Contextual annotations must match in count and order; text and parameter checks are optional.
    struct ExpectedOutput
    {
        core::DiagnosticLevel                                   level;
        core::DiagnosticDefinition                              diagnostic;
        std::optional<std::vector<ExpectedDiagnosticParameter>> parameters;
        std::optional<std::string>                              content;
        utility::Optional<SourceLocation>                       location = std::nullopt;
        std::vector<ExpectedDiagnosticAnnotation>               annotations;

        [[nodiscard]] bool matches(
            core::Diagnostic const&    actual,
            sources::SourceTree const& source_tree
        ) const;
    };

    [[nodiscard]] ExpectedOutput log(std::string message);

    /// An expected error at a line and column of MAIN_SOURCE_FILE.
    [[nodiscard]] ExpectedOutput error(
        core::DiagnosticDefinition               diagnostic,
        size_t                                   line,
        size_t                                   column,
        std::vector<ExpectedDiagnosticParameter> parameters = {}
    );
    [[nodiscard]] ExpectedOutput error(
        core::DiagnosticDefinition               diagnostic,
        SourceLocation                           location,
        std::vector<ExpectedDiagnosticParameter> parameters = {}
    );

    /// An expected warning at a line and column of MAIN_SOURCE_FILE.
    [[nodiscard]] ExpectedOutput warning(
        core::DiagnosticDefinition               diagnostic,
        size_t                                   line,
        size_t                                   column,
        std::vector<ExpectedDiagnosticParameter> parameters = {}
    );
    [[nodiscard]] ExpectedOutput warning(
        core::DiagnosticDefinition               diagnostic,
        SourceLocation                           location,
        std::vector<ExpectedDiagnosticParameter> parameters = {}
    );

    std::ostream& operator<<(std::ostream& out, ExpectedOutput const& output);
    std::ostream& operator<<(
        std::ostream&                       out,
        ExpectedDiagnosticAnnotation const& annotation
    );
    std::ostream& operator<<(std::ostream& out, SourceLocation const& location);

    struct SourceTest
    {
        /// The entry source code, compiled as the top-level source file MAIN_SOURCE_FILE.
        std::string_view source;
        /// Further files in the project, available for example to include.
        std::vector<Source>         additional_sources = {};
        Compilation                 expected_compilation;
        std::vector<ExpectedOutput> expected_output = {};
    };

    /// Compile the test's sources and check the compilation result and the compiler output.
    void checkSource(SourceTest const& test);
}

#endif
