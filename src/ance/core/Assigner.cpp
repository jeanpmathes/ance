#include "ance/core/Assigner.h"

ance::core::Assigner::operator Value() const
{
    return value_;
}

bool ance::core::Assigner::hasSymbol() const
{
    return value_ != UNSPECIFIED;
}

std::string ance::core::Assigner::getSymbol() const
{
    if (!hasSymbol()) return "";

    switch (value_)
    {
        case COPY_ASSIGNMENT:
            return ":=";
        case MOVE_ASSIGNMENT:
            return "<-";

        default:
            return "";
    }
}

std::ostream& ance::core::operator<<(std::ostream& out, Assigner const& assigner)
{
    switch (assigner.value_)
    {
        case Assigner::COPY_ASSIGNMENT:
        case Assigner::MOVE_ASSIGNMENT:
            return out << assigner.getSymbol();

        case Assigner::UNSPECIFIED:
            return out << "unspecified";
    }

    return out << "unknown";
}
