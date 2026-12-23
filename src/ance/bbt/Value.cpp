#include "ance/bbt/Value.h"

#include <algorithm>
#include <cassert>
#include <ranges>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "ance/bbt/Type.h"

namespace ance::bbt
{
    Value::Value(
        utility::Optional<utility::Shared<Type const>> type,
        TypeContext&                                   type_context
    )
        : type_(std::move(type)),
          type_context_(type_context)
    {}

    utility::Shared<Type const> Value::type() const
    {
        return type_.hasValue() ? type_.value() : type_context_.Type();
    }

    utility::Optional<utility::Shared<Value const>> Value::access(
        size_t,
        utility::Shared<Value const>*,
        TypeContext&
    ) const
    {
        // By default, access is not supported.

        return std::nullopt;
    }

    bool Value::operator==(Value const& other) const
    {
        return equals(other);
    }

    bool Value::operator!=(Value const& other) const
    {
        return !equals(other);
    }

    utility::Shared<Type const> Unit::staticType(TypeContext& type_context)
    {
        return type_context.Unit();
    }

    Unit::Unit(TypeContext& type_context)
        : Value(type_context.Unit(), type_context),
          ValueBase()
    {}

    utility::Shared<Unit> Unit::make(TypeContext& type_context)
    {
        return utility::makeShared<Unit>(type_context);
    }

    std::string Unit::toString() const
    {
        return "()";
    }

    bool Unit::equals(Unit const&) const
    {
        return true;
    }

    utility::Shared<Type const> Bool::staticType(TypeContext& type_context)
    {
        return type_context.Bool();
    }

    Bool::Bool(bool const value, TypeContext& type_context)
        : Value(type_context.Bool(), type_context),
          ValueBase(),
          value_(value)
    {}

    utility::Shared<Bool> Bool::make(bool const value, TypeContext& type_context)
    {
        return utility::makeShared<Bool>(value, type_context);
    }

    std::string Bool::toString() const
    {
        return value_ ? "true" : "false";
    }

    bool Bool::value() const
    {
        return value_;
    }

    bool Bool::equals(Bool const& other) const
    {
        return value_ == other.value_;
    }

    utility::Shared<Type const> Size::staticType(TypeContext& type_context)
    {
        return type_context.Size();
    }

    Size::Size(size_t const value, TypeContext& type_context)
        : Value(type_context.Size(), type_context),
          ValueBase(),
          value_(value)
    {}

    utility::Shared<Size> Size::make(size_t value, TypeContext& type_context)
    {
        return utility::makeShared<Size>(value, type_context);
    }

    utility::Shared<Size> Size::make(std::string const& value, TypeContext& type_context)
    {
        // todo: should use llvm::APInt and it should know the actual bit size here already (maybe through type context)
        // todo: should also do the checks that it is only within the guaranteed ranges

        return make(std::stoull(value), type_context);
    }

    std::string Size::toString() const
    {
        return std::to_string(value_);
    }

    size_t Size::value() const
    {
        return value_;
    }

    bool Size::equals(Size const& other) const
    {
        return value_ == other.value_;
    }

    Float::Float(llvm::APFloat value, TypeContext& type_context)
        : Value(
              type_context.Float(core::Precision::get(value.getSemantics())),
              type_context
          ),
          ValueBase(),
          value_(std::move(value))
    {}

    utility::Shared<Float> Float::make(llvm::APFloat value, TypeContext& type_context)
    {
        switch (core::Precision::get(value.getSemantics()))
        {
            case core::Precision::HALF:
                return Half::make(std::move(value), type_context);
            case core::Precision::SINGLE:
                return Single::make(std::move(value), type_context);
            case core::Precision::DOUBLE:
                return Double::make(std::move(value), type_context);
            case core::Precision::QUAD:
                return Quad::make(std::move(value), type_context);
        }

        throw std::invalid_argument("Invalid precision");
    }

    utility::Shared<Float> Float::make(
        std::string const&    value,
        core::Precision const precision,
        TypeContext&          type_context
    )
    {
        return make(llvm::APFloat(precision.getLlvmSemantics(), value), type_context);
    }

    utility::Shared<Float> Float::makeZero(
        core::Precision const precision,
        TypeContext&          type_context
    )
    {
        return make(llvm::APFloat::getZero(precision.getLlvmSemantics()), type_context);
    }

    std::string Float::toString() const
    {
        llvm::SmallVector<char, 32> number;
        value_.toString(number);

        std::string const suffix =
            core::Precision::get(value_.getSemantics()).getSuffix();

        std::string result;
        result.reserve(number.size() + suffix.size());

        result.append(number.begin(), number.end());
        result.append(suffix);

        return result;
    }

    llvm::APFloat Float::value() const
    {
        return value_;
    }

    bool Float::equals(Float const& other) const
    {
        return value_ == other.value_;
    }

    utility::Shared<Type const> Half::staticType(TypeContext& type_context)
    {
        return type_context.Float(core::Precision::HALF);
    }

    Half::Half(llvm::APFloat value, TypeContext& type_context)
        : Value(staticType(type_context), type_context),
          Float(std::move(value), type_context)
    {
        assert(
            core::Precision::get(this->value().getSemantics()) == core::Precision::HALF
        );
    }

    utility::Shared<Half> Half::make(llvm::APFloat value, TypeContext& type_context)
    {
        return utility::makeShared<Half>(std::move(value), type_context);
    }

    utility::Shared<Type const> Single::staticType(TypeContext& type_context)
    {
        return type_context.Float(core::Precision::SINGLE);
    }

    Single::Single(llvm::APFloat value, TypeContext& type_context)
        : Value(staticType(type_context), type_context),
          Float(std::move(value), type_context)
    {
        assert(
            core::Precision::get(this->value().getSemantics()) == core::Precision::SINGLE
        );
    }

    utility::Shared<Single> Single::make(llvm::APFloat value, TypeContext& type_context)
    {
        return utility::makeShared<Single>(std::move(value), type_context);
    }

    utility::Shared<Type const> Double::staticType(TypeContext& type_context)
    {
        return type_context.Float(core::Precision::DOUBLE);
    }

    Double::Double(llvm::APFloat value, TypeContext& type_context)
        : Value(staticType(type_context), type_context),
          Float(std::move(value), type_context)
    {
        assert(
            core::Precision::get(this->value().getSemantics()) == core::Precision::DOUBLE
        );
    }

    utility::Shared<Double> Double::make(llvm::APFloat value, TypeContext& type_context)
    {
        return utility::makeShared<Double>(std::move(value), type_context);
    }

    utility::Shared<Type const> Quad::staticType(TypeContext& type_context)
    {
        return type_context.Float(core::Precision::QUAD);
    }

    Quad::Quad(llvm::APFloat value, TypeContext& type_context)
        : Value(staticType(type_context), type_context),
          Float(std::move(value), type_context)
    {
        assert(
            core::Precision::get(this->value().getSemantics()) == core::Precision::QUAD
        );
    }

    utility::Shared<Quad> Quad::make(llvm::APFloat value, TypeContext& type_context)
    {
        return utility::makeShared<Quad>(std::move(value), type_context);
    }

    utility::Shared<Type const> Identifier::staticType(TypeContext& type_context)
    {
        return type_context.Identifier();
    }

    Identifier::Identifier(core::Identifier const& identifier, TypeContext& type_context)
        : Value(type_context.Identifier(), type_context),
          ValueBase(),
          identifier_(identifier)
    {}

    utility::Shared<Identifier> Identifier::make(
        core::Identifier const& identifier,
        TypeContext&            type_context
    )
    {
        return utility::makeShared<Identifier>(identifier, type_context);
    }

    std::string Identifier::toString() const
    {
        return "#" + std::string(identifier_.text());
    }

    core::Identifier const& Identifier::value() const
    {
        return identifier_;
    }

    bool Identifier::equals(Identifier const& other) const
    {
        return identifier_.text() == other.identifier_.text();
    }

    utility::Shared<Type const> Location::staticType(TypeContext& type_context)
    {
        return type_context.Location();
    }

    Location::Location(core::Location const& location, TypeContext& type_context)
        : Value(type_context.Location(), type_context),
          ValueBase(),
          location_(location)
    {}

    utility::Shared<Location> Location::make(
        core::Location const& location,
        TypeContext&          type_context
    )
    {
        return utility::makeShared<Location>(location, type_context);
    }

    std::string Location::toString() const
    {
        std::stringstream ss;
        ss << location_;
        return ss.str();
    }

    core::Location const& Location::value() const
    {
        return location_;
    }

    bool Location::equals(Location const& other) const
    {
        return location_ == other.location_;
    }

    utility::Shared<Type const> String::staticType(TypeContext& type_context)
    {
        return type_context.String();
    }

    String::String(std::string value, TypeContext& type_context)
        : Value(type_context.String(), type_context),
          ValueBase(),
          value_(std::move(value))
    {}

    utility::Shared<String> String::make(std::string value, TypeContext& type_context)
    {
        return utility::makeShared<String>(std::move(value), type_context);
    }

    std::string String::toString() const
    {
        return std::format("\"{}\"", value_);
    }

    std::string const& String::value() const
    {
        return value_;
    }

    bool String::equals(String const& other) const
    {
        return value_ == other.value_;
    }

    Array::Array(
        utility::Shared<Type const>                 array_type,
        utility::List<utility::Shared<Value const>> element_list,
        TypeContext&                                type_context
    )
        : Value(array_type, type_context),
          ValueBase(),
          elements_(std::move(element_list))
    {}

    utility::Shared<Array> Array::make(
        utility::Shared<Type const>                 array_type,
        utility::List<utility::Shared<Value const>> element_list,
        TypeContext&                                type_context
    )
    {
        return utility::makeShared<Array>(
            std::move(array_type),
            std::move(element_list),
            type_context
        );
    }

    std::string Array::toString() const
    {
        std::string result = "[";

        for (size_t const index : std::views::iota(size_t {0}, elements_.size()))
        {
            if (index > 0) result += ", ";
            result += elements_[index]->toString();
        }

        result += ']';
        return result;
    }

    utility::Optional<utility::Shared<Value const>> Array::access(
        size_t const                  index,
        utility::Shared<Value const>* replacement,
        TypeContext&                  type_context
    ) const
    {
        if (index >= elements_.size())
        {
            return std::nullopt;
        }

        if (replacement == nullptr)
        {
            return elements_[index];
        }

        utility::List<utility::Shared<Value const>> elements_copy;
        elements_copy.reserve(elements_.size());
        std::ranges::copy(elements_, std::back_inserter(elements_copy));

        assert((*replacement)->type() == type()->getConstructingType(0));
        elements_copy[index] = *replacement;

        return make(type(), std::move(elements_copy), type_context);
    }

    std::span<utility::Shared<Value const> const> Array::elements() const
    {
        return elements_;
    }

    bool Array::equals(Array const& other) const
    {
        if (type()->equals(*other.type())) return false;
        if (elements_.size() != other.elements_.size()) return false;

        return std::ranges::equal(
            elements_,
            other.elements_,
            [](auto const& left, auto const& right) { return left == right; }
        );
    }

    bool Array::isEmpty() const
    {
        return elements_.empty();
    }

    size_t Array::length() const
    {
        return elements_.size();
    }
}

std::ostream& ance::bbt::operator<<(std::ostream& out, Value const& value)
{
    return out << value.toString();
}
