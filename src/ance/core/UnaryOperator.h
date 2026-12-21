#ifndef ANCE_CORE_UNARYOPERATOR_H_
#define ANCE_CORE_UNARYOPERATOR_H_

#include <ostream>
#include <string>

#include "ance/core/Diagnostic.h"

namespace ance::core
{
    /// Any unary operator.
    class UnaryOperator
    {
      public:
        ENABLE_AS_DIAGNOSTIC_PARAMETER;

        enum Value
        {
            /// Any unspecified operator, used as a default value for error handling and such.
            UNSPECIFIED, // todo: remove, replace with optional in AST/RST

            /// The logical not operator. Inverts a boolean value.
            NOT,

            /// The bitwise not operator. Inverts an integer or otherwise binary value.
            BITWISE_NOT,

            /// The arithmetic negation operator. Inverts a numerical value.
            NEGATION, // todo: for integers, check that value is invertible
        };

        UnaryOperator() = default;
        constexpr UnaryOperator(Value const val)
            : value_(val) {} // NOLINT(google-explicit-constructor)

                 operator Value() const; // NOLINT(google-explicit-constructor)
        explicit operator bool() = delete;

        [[nodiscard]] std::string toString() const;
        [[nodiscard]] std::string toShortName() const;

        friend std::ostream& operator<<(
            std::ostream&        out,
            UnaryOperator const& unary_operator
        );

      private:
        Value value_;
    };
}

#endif
