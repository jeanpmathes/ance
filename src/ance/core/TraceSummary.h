#ifndef ANCE_CORE_TRACESUMMARY_H
#define ANCE_CORE_TRACESUMMARY_H

#include <cstddef>
#include <functional>
#include <ostream>
#include <ranges>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "ance/core/Diagnostic.h"

namespace ance::core
{
    /// A structured summary of named properties describing a node or entity for tracing.
    /// Property values stay structured until the summary is printed, so nested summaries and
    /// lists compare structurally and only string values need quoting.
    class TraceSummary
    {
      public:
        ENABLE_AS_DIAGNOSTIC_PARAMETER;

        struct Property;

        /// The value of a summary property.
        class Value
        {
          public:
            /// Text produced by stream insertion, printed as-is.
            static Value formatted(std::string text);
            /// A string, printed quoted when it is empty or contains a delimiter (`,`, `=`, `{`, `}`),
            /// so that it cannot be mistaken for summary structure.
            static Value string(std::string text);
            static Value summary(TraceSummary const& summary);
            static Value list(std::vector<Value> elements);

            friend std::ostream& operator<<(std::ostream& out, Value const& value);
            friend bool          operator==(Value const& lhs, Value const& rhs);

          private:
            enum class Kind
            {
                FORMATTED,
                STRING,
                SUMMARY,
                LIST
            };

            explicit Value(Kind kind);

            Kind kind_;

            /// The text of formatted and string values, or the name of a summary.
            std::string           text_       = {};
            std::vector<Property> properties_ = {};
            std::vector<Value>    elements_   = {};
        };

        struct Property
        {
            std::string key;
            Value       value;

            friend bool operator==(Property const& lhs, Property const& rhs);
        };

        TraceSummary() = default;
        explicit TraceSummary(std::string name);

        [[nodiscard]] std::string const&           name() const noexcept;
        [[nodiscard]] std::vector<Property> const& properties() const noexcept;

        /// Add a property. Strings are kept as strings, null pointers print as null, and
        /// summaries are nested. Other values are formatted through stream insertion.
        template<typename T>
        void add(std::string key, T const& value)
        {
            properties_.push_back({.key = std::move(key), .value = makeValue(value)});
        }

        /// Add a list property with one element per element of the range, after applying the projection.
        template<std::ranges::input_range Range, typename Projection = std::identity>
        void addList(std::string key, Range const& range, Projection projection = {})
        {
            std::vector<Value> elements;

            for (auto const& element : range)
            {
                elements.push_back(makeValue(std::invoke(projection, element)));
            }

            properties_.push_back(
                {.key = std::move(key), .value = Value::list(std::move(elements))}
            );
        }

        friend std::ostream& operator<<(std::ostream& out, TraceSummary const& summary);
        friend bool          operator==(TraceSummary const& lhs, TraceSummary const& rhs);

      private:
        static Value makeValue(std::string const& value);
        static Value makeValue(char const* value);
        static Value makeValue(std::nullptr_t);
        static Value makeValue(bool value);
        static Value makeValue(TraceSummary const& summary);

        template<typename T>
        static Value makeValue(T const& value)
        {
            std::ostringstream stream;
            stream << value;
            return Value::formatted(stream.str());
        }

        std::string           name_;
        std::vector<Property> properties_;
    };
}

#endif
