#ifndef ANCE_UTILITY_TYPELIST_H
#define ANCE_UTILITY_TYPELIST_H

#include <array>
#include <cassert>
#include <concepts>
#include <type_traits>

namespace ance::utility
{
    /// A compile-time list of types.
    template<typename... Types>
    struct TypeList
    {
        /// The number of types in the list.
        static constexpr size_t size = sizeof...(Types);

        /// Whether the given type occurs in the list.
        template<typename Type>
        static constexpr bool contains = (std::same_as<Type, Types> || ...);

        /// Gets the index of the first occurrence of the given type in the list.
        /// \tparam Type The type to get the index of.
        /// \return The index of the first occurrence of the type in the list.
        template<typename Type>
            requires contains<Type>
        static constexpr size_t indexOf()
        {
            std::array<bool, sizeof...(Types)> const matches {
                std::same_as<Type, Types>...
            };

            size_t index = 0;
            while (!matches[index]) index += 1;

            return index;
        }

        /// Calls a visitor with the type at the given position and returns its result.
        /// \tparam Visitor The type of the visitor. Must have the same return type for all types in the list.
        /// \param index The index of the type to visit.
        /// \param visitor The visitor to call.
        /// \return The result of the visitor.
        template<typename Visitor>
        static decltype(auto) visitAt(size_t const index, Visitor&& visitor)
        {
            assert(index < size);

            using Result =
                std::common_type_t<decltype(visitor.template operator()<Types>())...>;

            std::array<Result (*)(Visitor&), sizeof...(Types)> constexpr visits {
                [](Visitor& target) -> Result {
                    return target.template operator()<Types>();
                }...
            };

            return visits[index](visitor);
        }

        /// Calls a visitor with each type in the list, in order.
        /// \tparam Visitor The type of the visitor.
        /// \param visitor The visitor to call.
        template<typename Visitor>
        static void forEach(Visitor&& visitor)
        {
            (visitor.template operator()<Types>(), ...);
        }
    };
}

#endif
