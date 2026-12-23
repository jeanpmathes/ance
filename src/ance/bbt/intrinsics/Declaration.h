#ifndef ANCE_BBT_INTRINSICS_DECLARATION_H
#define ANCE_BBT_INTRINSICS_DECLARATION_H

#include <algorithm>
#include <array>
#include <concepts>
#include <functional>
#include <string_view>

#include "ance/utility/Containers.h"
#include "ance/utility/Owners.h"
#include "ance/utility/StringLiteral.h"
#include "ance/utility/TypeList.h"

#include "ance/core/Identifier.h"
#include "ance/core/Location.h"

#include "ance/bbt/Signature.h"
#include "ance/bbt/Value.h"
#include "ance/bbt/intrinsics/Operation.h"

namespace ance::bbt
{
    class TypeContext;
}

namespace ance::bbt::intrinsics
{

    /// Declare a parameter of an intrinsic signature.
    /// \tparam Name The name of the parameter, used in diagnostics.
    /// \tparam DeclaredType The value class of the parameter.
    template<utility::StringLiteral Name, typename DeclaredType>
    struct Parameter
    {
        using Type = DeclaredType;

        /// Gets the name of the parameter.
        static constexpr std::string_view name()
        {
            return Name.view();
        }
    };

    /// Declares a variadic parameter of an intrinsic signature.
    /// A variadic parameter must be the last parameter of a signature.
    /// \tparam Name The name of the parameter, used in diagnostics.
    /// \tparam Element The value class of the elements of the variadic parameter.
    template<utility::StringLiteral Name, typename Element>
    struct Variadic
    {
        using Type = Element;

        /// Gets the name of the parameter.
        static constexpr std::string_view name()
        {
            return Name.view();
        }
    };

    /// Any T that can be used as a parameter of an intrinsic signature.
    template<typename T>
    concept ParameterDeclaration = requires {
        { T::name() } -> std::same_as<std::string_view>;
        typename T::Type;
    };

    template<typename T>
    constexpr bool is_variadic = false;

    template<utility::StringLiteral Name, typename Element>
    constexpr bool is_variadic<Variadic<Name, Element>> = true;

    /// Any T that represents a variadic parameter.
    template<typename T>
    concept VariadicParameter = ParameterDeclaration<T> && is_variadic<T>;

    /// Returns true if no parameter except the last one is variadic.
    template<ParameterDeclaration... Parameters>
    constexpr bool hasVariadicOnlyAtEnd()
    {
        std::array<bool, sizeof...(Parameters)> const variadic {
            VariadicParameter<Parameters>...
        };

        return variadic.empty()
            || std::ranges::none_of(
                   variadic.begin(),
                   variadic.end() - 1,
                   std::identity {}
            );
    }

    /// Appends the parameter to the list of runtime parameters.
    /// \tparam Appended The parameter to append. It must be a valid parameter declaration.
    /// \param parameters The list of runtime parameters to append to.
    /// \param type_context The type context that provides the types.
    template<ParameterDeclaration Appended>
    void appendParameter(
        utility::List<Signature::Parameter>& parameters,
        TypeContext&                         type_context
    )
    {
        if constexpr (VariadicParameter<Appended>)
        {
            static_assert(
                std::same_as<typename Appended::Type, Value>,
                "Variadic parameters must be of type Value."
            );
        }
        else
        {
            static_assert(
                requires { Appended::Type::staticType(type_context); },
                "Standard parameter types must provide a static type provider method."
            );

            parameters.emplace_back(
                core::Identifier::make(
                    std::string(Appended::name()),
                    core::Location::nowhere()
                ),
                Appended::Type::staticType(type_context)
            );
        }
    }

    /// Declares an intrinsic with its name and its signature.
    /// \tparam Self The declaring struct itself, e.g. Resolve in struct Resolve : Declaration<Resolve, ...>.
    /// \tparam Name The name of the intrinsic.
    /// \tparam Signature The signature of the intrinsic, written as a function type of value classes, where Value stands for any value.
    template<typename Self, utility::StringLiteral Name, typename Signature>
    struct Declaration;

    template<
        typename Self,
        utility::StringLiteral Name,
        typename Return,
        ParameterDeclaration... Parameters>
    struct Declaration<Self, Name, Return(Parameters...)>
    {
        static_assert(
            hasVariadicOnlyAtEnd<Parameters...>(),
            "Only the last parameter may be variadic."
        );

        /// The type of the return value of the intrinsic.
        using ReturnType = Return;

        /// The types of the parameters of the intrinsic.
        using ParameterList = utility::TypeList<Parameters...>;

        /// Whether the intrinsic has a variadic parameter.
        static constexpr bool has_variadic_parameter =
            (VariadicParameter<Parameters> || ...);

        /// Gets the name of the intrinsic.
        static constexpr std::string_view name()
        {
            return Name.view();
        }

        /// Gets the signature of the intrinsic.
        /// \param type_context The type context that provides the types.
        /// \return The signature of the intrinsic.
        static Signature signature(TypeContext& type_context)
        {
            utility::List<Signature::Parameter> parameters;
            (appendParameter<Parameters>(parameters, type_context), ...);

            return {
                core::Identifier::make(std::string(name()), core::Location::nowhere()),
                std::move(parameters),
                has_variadic_parameter
            };
        }

        /// Makes an intrinsic operation for this intrinsic.
        static utility::Owned<Operation> make()
        {
            static_assert(
                std::derived_from<Self, Declaration>,
                "An intrinsic must pass itself as the first argument of its declaration."
            );

            return utility::makeOwned<Operation>(Operation::declaredBy<Self>());
        }
    };

    /// Any T that is a declaration of an intrinsic.
    template<typename T>
    concept Intrinsic = requires {
        { T::name() } -> std::same_as<std::string_view>;
        typename T::ReturnType;
        typename T::ParameterList;
    };
}

#endif
