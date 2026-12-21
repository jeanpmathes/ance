#include "ance/core/TraceSummary.h"

#include <string_view>
#include <utility>

namespace
{
    bool isAmbiguous(std::string_view const text)
    {
        return text.empty() || text.find_first_of(",={}") != std::string_view::npos;
    }

    void printQuoted(std::ostream& out, std::string_view const text)
    {
        out << '"';

        for (char const character : text)
        {
            if (character == '"' || character == '\\') out << '\\';
            out << character;
        }

        out << '"';
    }

    void printSummary(
        std::ostream&                                          out,
        std::string const&                                     name,
        std::vector<ance::core::TraceSummary::Property> const& properties
    )
    {
        out << name;

        if (properties.empty()) return;

        out << " {";

        for (size_t index = 0; index < properties.size(); index++)
        {
            if (index > 0) out << ", ";

            out << properties[index].key << '=' << properties[index].value;
        }

        out << '}';
    }
}

ance::core::TraceSummary::Value::Value(Kind const kind) : kind_(kind) {}

ance::core::TraceSummary::Value ance::core::TraceSummary::Value::formatted(
    std::string text
)
{
    Value value(Kind::FORMATTED);
    value.text_ = std::move(text);
    return value;
}

ance::core::TraceSummary::Value ance::core::TraceSummary::Value::string(std::string text)
{
    Value value(Kind::STRING);
    value.text_ = std::move(text);
    return value;
}

ance::core::TraceSummary::Value ance::core::TraceSummary::Value::summary(
    TraceSummary const& summary
)
{
    Value value(Kind::SUMMARY);
    value.text_       = summary.name_;
    value.properties_ = summary.properties_;
    return value;
}

ance::core::TraceSummary::Value ance::core::TraceSummary::Value::list(
    std::vector<Value> elements
)
{
    Value value(Kind::LIST);
    value.elements_ = std::move(elements);
    return value;
}

std::ostream& ance::core::operator<<(std::ostream& out, TraceSummary::Value const& value)
{
    switch (value.kind_)
    {
        case TraceSummary::Value::Kind::FORMATTED:
            return out << value.text_;

        case TraceSummary::Value::Kind::STRING:
            if (isAmbiguous(value.text_)) printQuoted(out, value.text_);
            else out << value.text_;
            return out;

        case TraceSummary::Value::Kind::SUMMARY:
            printSummary(out, value.text_, value.properties_);
            return out;

        case TraceSummary::Value::Kind::LIST:
            out << '{';

            for (size_t index = 0; index < value.elements_.size(); index++)
            {
                if (index > 0) out << ", ";
                out << value.elements_[index];
            }

            return out << '}';
    }

    return out;
}

// Written out instead of defaulted, as clang 22 crashes on the recursive defaulted comparison.
bool ance::core::operator==(
    TraceSummary::Value const& lhs,
    TraceSummary::Value const& rhs
)
{
    return lhs.kind_ == rhs.kind_ && lhs.text_ == rhs.text_
        && lhs.properties_ == rhs.properties_ && lhs.elements_ == rhs.elements_;
}

bool ance::core::operator==(
    TraceSummary::Property const& lhs,
    TraceSummary::Property const& rhs
)
{
    return lhs.key == rhs.key && lhs.value == rhs.value;
}

ance::core::TraceSummary::TraceSummary(std::string name) : name_(std::move(name)) {}

std::string const& ance::core::TraceSummary::name() const noexcept
{
    return name_;
}

std::vector<ance::core::TraceSummary::Property> const& ance::core::TraceSummary::
    properties() const noexcept
{
    return properties_;
}

ance::core::TraceSummary::Value ance::core::TraceSummary::makeValue(
    std::string const& value
)
{
    return Value::string(value);
}

ance::core::TraceSummary::Value ance::core::TraceSummary::makeValue(
    char const* const value
)
{
    if (value == nullptr) return Value::formatted("null");

    return Value::string(value);
}

ance::core::TraceSummary::Value ance::core::TraceSummary::makeValue(std::nullptr_t)
{
    return Value::formatted("null");
}

ance::core::TraceSummary::Value ance::core::TraceSummary::makeValue(bool const value)
{
    return Value::formatted(value ? "true" : "false");
}

ance::core::TraceSummary::Value ance::core::TraceSummary::makeValue(
    TraceSummary const& summary
)
{
    return Value::summary(summary);
}

std::ostream& ance::core::operator<<(std::ostream& out, TraceSummary const& summary)
{
    printSummary(out, summary.name_, summary.properties_);
    return out;
}

bool ance::core::operator==(TraceSummary const& lhs, TraceSummary const& rhs)
{
    return lhs.name_ == rhs.name_ && lhs.properties_ == rhs.properties_;
}
