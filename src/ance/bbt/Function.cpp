#include "ance/bbt/Function.h"

#include <utility>

#include "ance/bbt/Type.h"

namespace ance::bbt
{
    Function::Function(
        Signature                   signature,
        utility::Shared<Type const> return_type,
        utility::Shared<Flow const> body,
        TypeContext&                type_context
    )
        : Value(type_context.Function(), type_context),
          ValueBase(),
          signature_(std::move(signature)),
          return_type_(std::move(return_type)),
          body_(std::move(body))
    {}

    core::Identifier const& Function::name() const
    {
        return signature_.name();
    }

    Signature Function::signature()
    {
        return signature_;
    }

    Signature const& Function::signature() const
    {
        return signature_;
    }

    utility::Shared<Type const> Function::returnType() const
    {
        return return_type_;
    }

    utility::Shared<Flow const> Function::body() const
    {
        return body_;
    }

    std::string Function::toString() const
    {
        return "@" + std::string(signature_.name().text());
    }

    bool Function::equals(Function const& other) const
    {
        return &other == this;
    }
}

std::ostream& operator<<(std::ostream& out, ance::bbt::Function const& function)
{
    out << function.name();
    return out;
}
