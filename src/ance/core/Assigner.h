#ifndef ANCE_CORE_ASSIGNER_H
#define ANCE_CORE_ASSIGNER_H

#include <cstdint>
#include <ostream>
#include <string>

#include "ance/core/Diagnostic.h"

namespace ance::core
{
    /// Defines an assignment operation.
    class Assigner
    {
      public:
        ENABLE_AS_DIAGNOSTIC_PARAMETER;

        enum Value : uint8_t
        {
            /// A simple copy assignment.
            COPY_ASSIGNMENT,

            /// A move assignment, which is a special assignment that copies and performs additional operations.
            /// It has no obligation to leave the source value in a valid state, allowing an overall cheaper transfer.
            MOVE_ASSIGNMENT,

            /// An unspecified assignment. The actual assignment can be inferred from the used types.
            UNSPECIFIED // todo: remove, replace with optional in AST/RST
        };

        Assigner() = default;
        constexpr Assigner(Value const val)
            : value_(val) {} // NOLINT(google-explicit-constructor)

                 operator Value() const; // NOLINT(google-explicit-constructor)
        explicit operator bool() = delete;

        /// Get whether this assignment is represented by a symbol.
        /// @return True if a symbol exists for this assignment.
        [[nodiscard]] bool hasSymbol() const;

        /// Get the symbol for this assignment.
        /// @return The symbol for this assignment.
        [[nodiscard]] std::string getSymbol() const;

        /// Writes the symbol, or "unspecified" for an assignment without a symbol.
        friend std::ostream& operator<<(std::ostream& out, Assigner const& assigner);

      private:
        Value value_;
    };
}

#endif
