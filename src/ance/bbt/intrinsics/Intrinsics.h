#ifndef ANCE_BBT_INTRINSICS_INTRINSICS_H
#define ANCE_BBT_INTRINSICS_INTRINSICS_H

#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

#include "ance/utility/StringLiteral.h"
#include "ance/utility/TypeList.h"

#include "ance/bbt/Type.h"
#include "ance/bbt/Value.h"
#include "ance/bbt/intrinsics/Declaration.h"
#include "ance/bbt/intrinsics/Operation.h"

namespace ance::cet
{
    class ScopeRef;
    class VariableRef;
}

namespace ance::bbt::intrinsics
{
    /// Does nothing.
    ///
    /// This intrinsic does not take any parameters and returns the unit type.
    struct NoOperation : Declaration<NoOperation, "nop", Unit()>
    {
    };

    /// Declares a variable in a scope.
    ///
    /// This intrinsic takes the following parameters:
    /// - The scope to declare the variable in.
    /// - The identifier of the variable to declare.
    /// - Whether the variable can be varied - if not, it is constant.
    /// - The type of the variable to declare.
    ///
    /// It returns a reference to the declared variable.
    struct Declare // todo: after compilation: maybe this should be a method on scope
        : Declaration<
              Declare,
              "declare",
              cet::VariableRef(
                  Parameter<"scope", cet::ScopeRef>,
                  Parameter<"identifier", Identifier>,
                  Parameter<"is_variable", Bool>,
                  Parameter<"type", Type>
              )>
    {
    };

    /// Finds a variable in the chain of scopes and provides a reference to it.
    ///
    /// This intrinsic takes the following parameters:
    /// - The scope to resolve the variable in.
    /// - The identifier of the variable to resolve.
    ///
    /// It returns a reference to the resolved variable.
    struct Resolve // todo: after compilation: maybe this should be a method on scope
        : Declaration<
              Resolve,
              "resolve",
              cet::VariableRef(
                  Parameter<"scope", cet::ScopeRef>,
                  Parameter<"identifier", Identifier>
              )>
    {
    };

    /// Erases a variable from a scope, making it inaccessible for future lookups.
    ///
    /// This intrinsic takes the following parameters:
    /// - The scope to erase the variable from.
    /// - The identifier of the variable to erase.
    ///
    /// It returns the unit type.
    struct Erase // todo: after compilation: maybe this should be a method on scope
        : Declaration<
              Erase,
              "erase",
              Unit(
                  Parameter<"scope", cet::ScopeRef>,
                  Parameter<"identifier", Identifier>
              )>
    {
    };

    /// Provides access to the parent scope of a scope.
    ///
    /// This intrinsic takes the following parameters:
    /// - The scope to get the parent of.
    ///
    /// It returns the parent scope.
    struct GetParent // todo: after compilation: maybe this should be a method on scope
        : Declaration<
              GetParent,
              "get_parent",
              cet::ScopeRef(Parameter<"scope", cet::ScopeRef>)>
    {
    };

    /// Converts a value to its string representation.
    ///
    /// This intrinsic takes the following parameters:
    /// - The value to convert.
    ///
    /// It returns the string representation of the value.
    template<typename Converted>
    struct ToString // todo: implement as core function
        : Declaration<
              ToString<Converted>,
              Converted::intrinsic_prefix + utility::StringLiteral("_2_str"),
              String(Parameter<"value", Converted>)>
    {
    };

    /// Logs a string message as compiler output.
    ///
    /// This intrinsic takes the following parameters:
    /// - The string message to log.
    /// - The location to log the message at.
    ///
    /// It returns the unit type.
    struct Log : Declaration<
                     Log,
                     "log",
                     Unit(Parameter<"message", String>, Parameter<"location", Location>)>
    {
    };

    /// Includes a file into the current compilation.
    ///
    /// This intrinsic takes the following parameters:
    /// - The path of the file to include.
    /// - The location of a file to use as base to resolve a relative path.
    ///
    /// It returns the unit type.
    struct Include : Declaration<
                         Include,
                         "include",
                         Unit(
                             Parameter<"path", String>, // todo: path type
                             Parameter<"base", Location>
                         )>
    {
    };

    /// Calls an intrinsic by its string name.
    /// This is a variadic intrinsic: only the first parameter is typed, the rest are untyped.
    ///
    /// This intrinsic takes the following parameters:
    /// - The name of the intrinsic to call (string).
    /// - Any number of additional arguments to pass to the intrinsic.
    ///
    /// It returns the result of the called intrinsic.
    struct
        CallIntrinsic // todo: remove variadic parameters, instead take a string and a list of arguments
        : Declaration<
              CallIntrinsic,
              "call_intrinsic",
              Value(Parameter<"name", String>, Variadic<"arguments", Value>)>
    {
    };

    // todo: a bit ugly that these are essentially type prefix + operator shorthand and not defined based on their values, causing duplication
    // todo: ideally the operators would be used directly to access the letters, and there would be a global constant file with the type prefix that is used by the types as well

    // todo: maybe these can be made generic in the same way that integer ops are, just not over bit size but precisions

    /// Computes logical negation of a boolean value.
    ///
    /// This intrinsic takes the following parameters:
    /// - The boolean to negate.
    ///
    /// It returns the negated boolean.
    template<typename Operand>
    struct Not : Declaration<
                     Not<Operand>,
                     Operand::intrinsic_prefix + utility::StringLiteral("_not"),
                     Operand(Parameter<"operand", Operand>)>
    {
    };

    /// Computes the bitwise negation of a value.
    ///
    /// This intrinsic takes the following parameters:
    /// - The value to invert.
    ///
    /// It returns the value with all bits inverted.
    template<typename Operand>
    struct BitwiseNot : Declaration<
                            BitwiseNot<Operand>,
                            Operand::intrinsic_prefix + utility::StringLiteral("_bitnot"),
                            Operand(Parameter<"operand", Operand>)>
    {
    };

    /// Computes the arithmetic negation of a value.
    ///
    /// This intrinsic takes the following parameters:
    /// - The value to negate.
    ///
    /// It returns the value with its sign changed.
    template<typename Operand>
    struct Negate : Declaration<
                        Negate<Operand>,
                        Operand::intrinsic_prefix + utility::StringLiteral("_neg"),
                        Operand(Parameter<"operand", Operand>)>
    {
    };

    /// Adds two values.
    ///
    /// This intrinsic takes the following parameters:
    /// - The left operand.
    /// - The right operand.
    ///
    /// It returns the sum of both operands.
    template<typename Operand>
    struct Add : Declaration<
                     Add<Operand>,
                     Operand::intrinsic_prefix + utility::StringLiteral("_add"),
                     Operand(Parameter<"left", Operand>, Parameter<"right", Operand>)>
    {
    };

    /// Subtracts one value from another.
    ///
    /// This intrinsic takes the following parameters:
    /// - The value to subtract from.
    /// - The value to subtract.
    ///
    /// It returns the difference of both operands.
    template<typename Operand>
    struct Subtract
        : Declaration<
              Subtract<Operand>,
              Operand::intrinsic_prefix + utility::StringLiteral("_sub"),
              Operand(Parameter<"left", Operand>, Parameter<"right", Operand>)>
    {
    };

    /// Multiplies two values.
    ///
    /// This intrinsic takes the following parameters:
    /// - The left operand.
    /// - The right operand.
    ///
    /// It returns the product of both operands.
    template<typename Operand>
    struct Multiply
        : Declaration<
              Multiply<Operand>,
              Operand::intrinsic_prefix + utility::StringLiteral("_mul"),
              Operand(Parameter<"left", Operand>, Parameter<"right", Operand>)>
    {
    };

    /// Divides one value by another.
    /// Dividing a size by zero is reported as an error.
    ///
    /// This intrinsic takes the following parameters:
    /// - The dividend.
    /// - The divisor.
    ///
    /// It returns the quotient of both operands.
    template<typename Operand>
    struct Divide : Declaration<
                        Divide<Operand>,
                        Operand::intrinsic_prefix + utility::StringLiteral("_div"),
                        Operand(Parameter<"left", Operand>, Parameter<"right", Operand>)>
    {
    };

    /// Computes the remainder of dividing one value by another.
    /// Dividing a size by zero is reported as an error.
    ///
    /// This intrinsic takes the following parameters:
    /// - The dividend.
    /// - The divisor.
    ///
    /// It returns the remainder of the division.
    template<typename Operand>
    struct Remainder
        : Declaration<
              Remainder<Operand>,
              Operand::intrinsic_prefix + utility::StringLiteral("_rem"),
              Operand(Parameter<"left", Operand>, Parameter<"right", Operand>)>
    {
    };

    /// Checks whether one value is less than another.
    ///
    /// This intrinsic takes the following parameters:
    /// - The left operand.
    /// - The right operand.
    ///
    /// It returns whether the left operand is less than the right operand.
    template<typename Operand>
    struct LessThan : Declaration<
                          LessThan<Operand>,
                          Operand::intrinsic_prefix + utility::StringLiteral("_lt"),
                          Bool(Parameter<"left", Operand>, Parameter<"right", Operand>)>
    {
    };

    /// Checks whether one value is less than or equal to another.
    ///
    /// This intrinsic takes the following parameters:
    /// - The left operand.
    /// - The right operand.
    ///
    /// It returns whether the left operand is less than or equal to the right operand.
    template<typename Operand>
    struct LessThanOrEqual
        : Declaration<
              LessThanOrEqual<Operand>,
              Operand::intrinsic_prefix + utility::StringLiteral("_le"),
              Bool(Parameter<"left", Operand>, Parameter<"right", Operand>)>
    {
    };

    /// Checks whether one value is greater than another.
    ///
    /// This intrinsic takes the following parameters:
    /// - The left operand.
    /// - The right operand.
    ///
    /// It returns whether the left operand is greater than the right operand.
    template<typename Operand>
    struct GreaterThan
        : Declaration<
              GreaterThan<Operand>,
              Operand::intrinsic_prefix + utility::StringLiteral("_gt"),
              Bool(Parameter<"left", Operand>, Parameter<"right", Operand>)>
    {
    };

    /// Checks whether one value is greater than or equal to another.
    ///
    /// This intrinsic takes the following parameters:
    /// - The left operand.
    /// - The right operand.
    ///
    /// It returns whether the left operand is greater than or equal to the right operand.
    template<typename Operand>
    struct GreaterThanOrEqual
        : Declaration<
              GreaterThanOrEqual<Operand>,
              Operand::intrinsic_prefix + utility::StringLiteral("_ge"),
              Bool(Parameter<"left", Operand>, Parameter<"right", Operand>)>
    {
    };

    /// Checks whether two values are equal.
    /// This intrinsic exists per type, as not every type supports equality.
    ///
    /// This intrinsic takes the following parameters:
    /// - The left operand.
    /// - The right operand.
    ///
    /// It returns whether both operands are equal.
    template<typename Operand>
    struct Equal : Declaration<
                       Equal<Operand>,
                       Operand::intrinsic_prefix + utility::StringLiteral("_eq"),
                       Bool(Parameter<"left", Operand>, Parameter<"right", Operand>)>
    {
    };

    /// Checks whether two values are not equal.
    /// This intrinsic exists per type, as not every type supports equality.
    ///
    /// This intrinsic takes the following parameters:
    /// - The left operand.
    /// - The right operand.
    ///
    /// It returns whether both operands are not equal.
    template<typename Operand>
    struct NotEqual : Declaration<
                          NotEqual<Operand>,
                          Operand::intrinsic_prefix + utility::StringLiteral("_ne"),
                          Bool(Parameter<"left", Operand>, Parameter<"right", Operand>)>
    {
    };

    /// The list of all intrinsics.
    /// If an intrinsic is declared above but not listed here, it is not available for use.
    using All = utility::TypeList<
        NoOperation,
        Declare,
        Resolve,
        Erase,
        GetParent,
        ToString<Bool>,
        ToString<Size>,
        ToString<Half>,
        ToString<Single>,
        ToString<Double>,
        ToString<Quad>,
        Not<Bool>,
        Log,
        Include,
        CallIntrinsic,

        Add<Size>,
        Subtract<Size>,
        Multiply<Size>,
        Divide<Size>,
        Remainder<Size>,
        BitwiseNot<Size>,
        LessThan<Size>,
        LessThanOrEqual<Size>,
        GreaterThan<Size>,
        GreaterThanOrEqual<Size>,
        Equal<Size>,
        NotEqual<Size>,

        Add<Half>,
        Subtract<Half>,
        Multiply<Half>,
        Divide<Half>,
        Remainder<Half>,
        Negate<Half>,
        LessThan<Half>,
        LessThanOrEqual<Half>,
        GreaterThan<Half>,
        GreaterThanOrEqual<Half>,
        Equal<Half>,
        NotEqual<Half>,

        Add<Single>,
        Subtract<Single>,
        Multiply<Single>,
        Divide<Single>,
        Remainder<Single>,
        Negate<Single>,
        LessThan<Single>,
        LessThanOrEqual<Single>,
        GreaterThan<Single>,
        GreaterThanOrEqual<Single>,
        Equal<Single>,
        NotEqual<Single>,

        Add<Double>,
        Subtract<Double>,
        Multiply<Double>,
        Divide<Double>,
        Remainder<Double>,
        Negate<Double>,
        LessThan<Double>,
        LessThanOrEqual<Double>,
        GreaterThan<Double>,
        GreaterThanOrEqual<Double>,
        Equal<Double>,
        NotEqual<Double>,

        Add<Quad>,
        Subtract<Quad>,
        Multiply<Quad>,
        Divide<Quad>,
        Remainder<Quad>,
        Negate<Quad>,
        LessThan<Quad>,
        LessThanOrEqual<Quad>,
        GreaterThan<Quad>,
        GreaterThanOrEqual<Quad>,
        Equal<Quad>,
        NotEqual<Quad>,

        Equal<Bool>,
        NotEqual<Bool>,

        Equal<Unit>,
        NotEqual<Unit>,

        Equal<String>,
        NotEqual<String>,

        Equal<Identifier>,
        NotEqual<Identifier>,

        Equal<Location>,
        NotEqual<Location>,

        Equal<Type>,
        NotEqual<Type>>;

    /// Checks whether every intrinsic has a unique name.
    ///
    /// \tparam Declarations The intrinsics to check.
    /// \return True if all names are unique.
    template<Intrinsic... Declarations>
    constexpr bool areNamesUnique(utility::TypeList<Declarations...>)
    {
        std::array<std::string_view, sizeof...(Declarations)> names {
            Declarations::name()...
        };
        std::ranges::sort(names);

        for (size_t index = 1; index < names.size(); index++)
        {
            if (names[index - 1] == names[index]) return false;
        }

        return true;
    }

    static_assert(areNamesUnique(All {}), "Every intrinsic must have a unique name.");

    template<typename Intrinsic>
    Operation Operation::declaredBy()
    {
        return Operation(All::indexOf<Intrinsic>());
    }

    template<typename Visitor>
    decltype(auto) Operation::visit(Visitor&& visitor) const
    {
        return All::visitAt(index_, std::forward<Visitor>(visitor));
    }
}

#endif
