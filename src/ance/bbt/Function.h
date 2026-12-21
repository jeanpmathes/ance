#ifndef ANCE_BBT_FUNCTION_H
#define ANCE_BBT_FUNCTION_H

#include <string>

#include "ance/utility/Owners.h"

#include "ance/core/Identifier.h"

#include "ance/bbt/Node.h"
#include "ance/bbt/Signature.h"
#include "ance/bbt/Value.h"

namespace ance::bbt
{
    class Type;
    class TypeContext;

    /// Represents a function.
    class Function final : public ValueBase<Function>
    {
      public:
        Function(
            Signature                   signature,
            utility::Shared<Type const> return_type,
            utility::Shared<Flow const> body,
            TypeContext&                type_context
        );
        ~Function() override = default;

        [[nodiscard]] core::Identifier const&     name() const;
        [[nodiscard]] Signature                   signature();
        [[nodiscard]] Signature const&            signature() const;
        [[nodiscard]] utility::Shared<Type const> returnType() const;

        [[nodiscard]] utility::Shared<Flow const> body() const;

        [[nodiscard]] std::string toString() const override;
        [[nodiscard]] bool        equals(Function const& other) const override;

      private:
        Signature                   signature_;
        utility::Shared<Type const> return_type_;

        utility::Shared<Flow const> body_;
    };
}

std::ostream& operator<<(std::ostream& out, ance::bbt::Function const& function);

#endif
