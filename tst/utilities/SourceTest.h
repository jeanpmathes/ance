#ifndef ANCE_TST_UTILITIES_SOURCETEST_H
#define ANCE_TST_UTILITIES_SOURCETEST_H

#include <any>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "ance/core/Diagnostic.h"
#include "ance/core/Identifier.h"
#include "ance/utility/Owners.h"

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

    std::ostream& operator<<(std::ostream& out, ExpectedOutput const& output);
    std::ostream& operator<<(
        std::ostream&                       out,
        ExpectedDiagnosticAnnotation const& annotation
    );
    std::ostream& operator<<(std::ostream& out, SourceLocation const& location);

    /// Compile source code and check whether the compilation result and compiler output match the expected values.
    /// \param source The only source code; will be considered as a top-level source file.
    /// \param expected_compilation The expected compilation result.
    /// \param expected_output The expected compiler output.
    void checkSource(
        std::string_view                      source,
        Compilation                           expected_compilation,
        std::initializer_list<ExpectedOutput> expected_output
    );

    /// Compile source code and check whether the compilation result and compiler output match the expected values.
    /// \param source The entry source code. It will be considered as a top-level source file.
    /// \param additional_sources Will be made available as additional files during compilation. The entry source code needs to include them first.
    /// \param expected_compilation The expected compilation result.
    /// \param expected_output The expected compiler output.
    void checkSources(
        std::string_view                      source,
        std::initializer_list<Source>         additional_sources,
        Compilation                           expected_compilation,
        std::initializer_list<ExpectedOutput> expected_output
    );

    struct SourceTest
    {
        std::string_view                      source;
        Compilation                           expected_compilation;
        std::initializer_list<ExpectedOutput> expected_output;
    };

    void checkSource(SourceTest const& test);

    struct SourcesTest
    {
        std::string_view                      source;
        std::initializer_list<Source>         additional_sources;
        Compilation                           expected_compilation;
        std::initializer_list<ExpectedOutput> expected_output;
    };

    void checkSources(SourcesTest const& test);
}

#endif
