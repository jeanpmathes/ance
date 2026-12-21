#include "ance/core/VariabilityModifier.h"

#include <stdexcept>

ance::core::VariabilityModifier::operator Value() const
{
    return value_;
}

std::string ance::core::VariabilityModifier::toString() const
{
    switch (value_)
    {
        case VARIABLE:
            return "var";

        case CONSTANT:
            return ""; // Because this is the default, it has no textual representation.
    }

    throw std::invalid_argument("Invalid variability modifier");
}

std::string ance::core::VariabilityModifier::toBindingKeyword() const
{
    switch (value_)
    {
        case VARIABLE:
            return "var";

        case CONSTANT:
            return "let";
    }

    throw std::invalid_argument("Invalid variability modifier");
}

bool ance::core::VariabilityModifier::isVariable() const
{
    return value_ == VARIABLE;
}

bool ance::core::VariabilityModifier::isConstant() const
{
    return value_ == CONSTANT;
}

std::ostream& ance::core::operator<<(
    std::ostream&              out,
    VariabilityModifier const& variability_modifier
)
{
    return out << variability_modifier.toBindingKeyword();
}
