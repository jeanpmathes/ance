#include "ance/core/ExecutionModifier.h"

ance::core::ExecutionModifier::operator Value() const
{
    return value_;
}

std::string ance::core::ExecutionModifier::toString() const
{
    switch (value_)
    {
        case COMPILETIME_EXECUTION:
            return "compile";
        case RUNTIME_EXECUTION:
            return "runtime";
        case ANY_EXECUTION:
            return "";
    }

    return "unknown";
}

std::ostream& ance::core::operator<<(
    std::ostream&            out,
    ExecutionModifier const& execution_modifier
)
{
    switch (execution_modifier.value_)
    {
        case ExecutionModifier::COMPILETIME_EXECUTION:
        case ExecutionModifier::RUNTIME_EXECUTION:
            return out << execution_modifier.toString();

        case ExecutionModifier::ANY_EXECUTION:
            return out << "any";
    }

    return out << "unknown";
}
