#include "ance/core/UnaryOperator.h"

#include <stdexcept>

ance::core::UnaryOperator::operator Value() const
{
    return value_;
}

std::string ance::core::UnaryOperator::toString() const
{
    switch (value_)
    {
        case UNSPECIFIED:
            return "/* unspecified */";

        case NOT:
            return "not";

        case BITWISE_NOT:
            return "<not>";

        case NEGATION:
            return "-";
    }

    throw std::invalid_argument("Invalid unary operator");
}

std::string ance::core::UnaryOperator::toShortName() const
{
    switch (value_)
    {
        case UNSPECIFIED:
            return "";

        case NOT:
            return "not";

        case BITWISE_NOT:
            return "bitnot";

        case NEGATION:
            return "neg";
    }

    throw std::invalid_argument("Invalid unary operator");
}

std::ostream& ance::core::operator<<(
    std::ostream&        out,
    UnaryOperator const& unary_operator
)
{
    return out << unary_operator.toString();
}
