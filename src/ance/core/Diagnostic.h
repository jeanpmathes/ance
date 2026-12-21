#ifndef ANCE_CORE_DIAGNOSTIC_H
#define ANCE_CORE_DIAGNOSTIC_H

#include <any>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ance/core/Location.h"

/// Opts a copyable type into being retained as a typed diagnostic parameter in compiler diagnostics.
///
/// Types using this macro must satisfy the following constraints:
/// 1. Copy Constructible: `std::copy_constructible<T>` must be true, as parameter values are stored
///    by value inside `std::any` within `DiagnosticAnnotation::parameters`.
/// 2. Stream Insertion: Must implement `operator<<(std::ostream&, T const&)` to format the value when
///    emitting the diagnostic text. The formatting must not leave persistent stream manipulators set.
/// 3. Value Semantics: The type must retain its own semantic state rather than referencing transient
///    external state.
#define ENABLE_AS_DIAGNOSTIC_PARAMETER static constexpr bool diagnostic_parameter = true

namespace ance::core
{
    /// Defines a diagnostic type with a unique identifier.
    struct DiagnosticDefinition
    {
        std::string_view id;
    };

    /// The severity of a compiler diagnostic.
    enum class DiagnosticLevel
    {
        /// Details of compiler operations, reported when tracing is enabled.
        TRACE,
        /// Informational output, including messages requested by the compiled program.
        INFO,
        /// A potential problem that permits compilation to succeed unless warnings are treated as errors.
        WARNING,
        /// A problem that causes compilation to fail.
        ERROR
    };

    /// Text describing what a diagnostic means at `location`.
    /// The location identifies the source range the text refers to, or a special location
    /// such as the project as a whole when no source range applies.
    struct DiagnosticAnnotation
    {
        Location    location;
        std::string message;

        /// Semantic values in stream-insertion order; literal wording and formatting are excluded.
        std::vector<std::any> parameters;

        /// Optional text beside the primary underline, separate from the diagnostic heading.
        std::optional<std::string> label;
    };

    /// A compiler diagnostic with a severity and annotations describing the issue.
    /// The first annotation contains the primary message; further annotations provide context.
    struct Diagnostic
    {
        std::string                       id;
        DiagnosticLevel                   level;
        std::vector<DiagnosticAnnotation> annotations;
    };

    /// Error and warning totals and whether the represented diagnostics cause compilation to fail.
    struct DiagnosticSummary
    {
        size_t errors;
        size_t warnings;
        bool   failed;
    };

    /// An interface for receiving diagnostics and summaries.
    class DiagnosticSink
    {
      public:
        virtual ~DiagnosticSink() = default;

        /// Receive a diagnostic with its primary annotation.
        /// The reporter calls this for each reported diagnostic.
        virtual void receiveDiagnostic(Diagnostic const& diagnostic) = 0;

        /// Receive error and warning totals and their compilation failure status.
        /// The reporter calls this for each explicit report() call, including when both totals are zero.
        virtual void receiveSummary(DiagnosticSummary const& summary) = 0;
    };
}

#endif
