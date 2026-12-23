#ifndef ANCE_BBT_INTRINSICS_OPERATION_H
#define ANCE_BBT_INTRINSICS_OPERATION_H

#include <optional>

#include "ance/utility/StringLiteral.h"

#include "ance/core/Diagnostic.h"
#include "ance/core/Identifier.h"

namespace ance::bbt::intrinsics
{
    /// Any intrinsic operation.
    class Operation
    {
      public:
        ENABLE_AS_DIAGNOSTIC_PARAMETER;

        template<typename Visitor>
        decltype(auto) visit(Visitor&& visitor) const;

        explicit operator bool() = delete;

        [[nodiscard]] bool operator==(Operation const& other) const = default;

        [[nodiscard]] core::Identifier identifier() const;
        [[nodiscard]] std::string      toString() const;

        /// Attempts to look up an intrinsic by its string name.
        static std::optional<Operation> fromString(std::string const& name);

        friend std::ostream& operator<<(std::ostream& out, Operation const& intrinsic);

      private:
        template<typename Self, utility::StringLiteral Name, typename Signature>
        friend struct Declaration;

        template<typename Intrinsic>
        static Operation declaredBy();

        explicit Operation(size_t index);

        size_t index_;
    };
}

#endif
