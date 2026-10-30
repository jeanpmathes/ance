#ifndef ANCE_CORE_REPORTER_H
#define ANCE_CORE_REPORTER_H

#include <concepts>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "Diagnostic.h"

namespace ance::core
{
    class AccessModifier;
    class Assigner;
    class BinaryOperator;
    class ExecutionModifier;
    class Identifier;
    class Precision;
    class UnaryOperator;
    class VariabilityModifier;

    /// A value that can be retained as a typed diagnostic parameter.
    /// Supports numbers, strings, identifiers, locations, compiler modifiers and
    /// operators, and streamable enums. Characters supply wording instead.
    /// Other copyable types opt in with `static constexpr bool diagnostic_parameter = true`.
    /// Opted-in types must retain their own state and preserve the stream's formatting.
    template<typename T>
    concept DiagnosticParameter =
        std::copy_constructible<T> && !std::same_as<T, char>
        && (std::integral<T> || std::floating_point<T> || std::same_as<T, std::string>
            || std::same_as<T, std::string_view> || std::same_as<T, Identifier>
            || std::same_as<T, Location> || std::same_as<T, AccessModifier>
            || std::same_as<T, Assigner> || std::same_as<T, BinaryOperator>
            || std::same_as<T, ExecutionModifier> || std::same_as<T, Precision>
            || std::same_as<T, UnaryOperator> || std::same_as<T, VariabilityModifier>
            || std::is_enum_v<T> || requires { requires T::diagnostic_parameter; })
        && requires(std::ostream& stream, T const& value) { stream << value; };

    /// Builds diagnostics and tracks reported errors and warnings.
    ///
    /// A diagnostic can contain multiple annotations, with the first being the
    /// primary annotation. Each annotation associates text with a location.
    /// An optional label can be supplied beside the underlined primary source range.
    class Reporter
    {
      public:
        /// Adds a related location and its description to a diagnostic.
        ///
        /// The description should explain how this location relates to the problem,
        /// for example "Covered by preceding pattern". Start with an uppercase letter
        /// and omit terminal punctuation.
        class Annotation
        {
          public:
            explicit Annotation(Location const& location);

            [[nodiscard]] Location const& location() const;

          private:
            Location location_;
        };

        /// Introduces text displayed beside the primary source underline.
        ///
        /// The label should clarify the underlined code or suggest a concrete correction,
        /// such as "omit this unit literal". Avoid merely repeating the main message.
        /// Start with a lowercase letter and omit terminal punctuation.
        ///
        /// Insert before adding any contextual annotations.
        struct Label
        {
        };

        /// Builds a diagnostic's main message and annotations.
        ///
        /// The main message should directly state the problem or cause, rather than
        /// stating a rule to follow or describing a fix, for example "Unreachable code".
        /// Start with an uppercase letter and omit terminal punctuation.
        class MessageBuilder
        {
          public:
            MessageBuilder() = delete;

            MessageBuilder(
                Reporter&                   reporter,
                DiagnosticLevel             level,
                DiagnosticDefinition const& definition,
                Location const&             location,
                bool                        enabled
            );
            MessageBuilder(MessageBuilder&& other) noexcept;

            MessageBuilder(MessageBuilder const&) = delete;

            MessageBuilder& operator=(MessageBuilder&& other) noexcept;
            MessageBuilder& operator=(MessageBuilder const&) = delete;

            ~MessageBuilder();

            /// Append wording or a supported parameter. Strings are retained as parameters;
            /// character strings and individual characters supply wording only.
            /// Booleans use true/false and numbers use decimal notation.
            /// Formatting manipulators are not supported.
            template<typename T>
                requires(
                    DiagnosticParameter<T> || std::same_as<T, char>
                    || std::same_as<std::decay_t<T>, char*>
                    || std::same_as<std::decay_t<T>, char const*>
                )
            MessageBuilder& operator<<(T const& value)
            {
                if (!annotations_.empty())
                {
                    auto& entry = annotations_.back();
                    if constexpr (std::same_as<T, signed char>
                                  || std::same_as<T, unsigned char>)
                        entry.stream() << static_cast<int>(value);
                    else entry.stream() << value;

                    if constexpr (std::is_same_v<std::decay_t<T>, std::string_view>)
                    {
                        entry.annotation.parameters.emplace_back(std::string(value));
                    }
                    else if constexpr (DiagnosticParameter<T>)
                    {
                        entry.annotation.parameters.emplace_back(value);
                    }
                }

                return *this;
            }

            MessageBuilder& operator<<(Annotation const& annotation);
            MessageBuilder& operator<<(Label);

            template<typename T>
            MessageBuilder& operator<<(T const&) = delete;

          private:
            Reporter*       reporter_;
            DiagnosticLevel level_;
            std::string     id_;

            struct AnnotationBuilder
            {
                explicit AnnotationBuilder(Location const& location)
                    : annotation {
                          .location   = location,
                          .message    = "",
                          .parameters = {},
                          .label      = std::nullopt
                      }
                {
                    message.setf(std::ios_base::boolalpha);
                    label.setf(std::ios_base::boolalpha);
                }

                DiagnosticAnnotation annotation;
                std::ostringstream   message;
                std::ostringstream   label;
                bool                 writing_label = false;

                std::ostringstream& stream()
                {
                    return writing_label ? label : message;
                }
            };
            std::vector<AnnotationBuilder> annotations_;
        };

        struct Options
        {
            bool trace_enabled;
            bool warning_as_error;
        };

        Reporter(DiagnosticSink& sink, Options const& options);

        Reporter(Reporter const&)            = delete;
        Reporter& operator=(Reporter const&) = delete;

        /// Start building a trace message if tracing is enabled.
        /// \param location The location in the source code where the trace is relevant.
        /// \param definition Identifies the trace event.
        /// \return A message builder that can be used to build the message describing the trace. The message is output when the message builder is destroyed.
        MessageBuilder trace(
            DiagnosticDefinition const& definition,
            Location const&             location
        );

        /// Start building an informational message.
        /// \param location The location in the source code where the information is relevant.
        /// \param definition Identifies the information event.
        /// \return A message builder that can be used to build the message describing the information. The message is output when the message builder is destroyed.
        MessageBuilder info(
            DiagnosticDefinition const& definition,
            Location const&             location
        );

        /// Start building a warning message.
        /// \param location The location in the source code where the warning occurred.
        /// \param definition Identifies the warning event.
        /// \return A message builder that can be used to build the message describing the warning. The message is output when the message builder is destroyed.
        MessageBuilder warning(
            DiagnosticDefinition const& definition,
            Location const&             location
        );

        /// Start building an error message. The error will prevent successful compilation.
        /// \param location The location in the source code where the error occurred.
        /// \param definition Identifies the error event.
        /// \return A message builder that can be used to build the message describing the error. The message is output when the message builder is destroyed.
        MessageBuilder error(
            DiagnosticDefinition const& definition,
            Location const&             location
        );

        /// Report a summary and clear the state.
        void report();

        /// Check whether compilation should fail.
        [[nodiscard]] bool isFailed() const;

        /// Get the number of reported errors.
        /// \return The error count.
        [[nodiscard]] size_t errorCount() const;

        /// Get the number of reported warnings.
        /// \return The warning count.
        [[nodiscard]] size_t warningCount() const;

        /// Check whether trace messages are enabled.
        /// \return True if trace messages are enabled, false otherwise.
        [[nodiscard]] bool isTraceEnabled() const;

      private:
        void           emit(Diagnostic const& diagnostic);
        MessageBuilder beginReport(
            DiagnosticLevel             level,
            DiagnosticDefinition const& definition,
            Location const&             location
        );

        DiagnosticSink& sink_;
        Options         options_;
        size_t          error_count_   = 0;
        size_t          warning_count_ = 0;
    };
}

#endif
