#ifndef ANCE_UTILITY_STRINGLITERAL_H
#define ANCE_UTILITY_STRINGLITERAL_H

#include <algorithm>
#include <array>
#include <string_view>

namespace ance::utility
{
    /// Allows using a string literal as a template argument.
    template<size_t Size>
    struct StringLiteral
    {
        constexpr StringLiteral() = default;

        /// Constructs a StringLiteral from a string literal.
        explicit(false) constexpr StringLiteral(char const (&text)[Size])
        {
            std::ranges::copy(text, characters.begin());
        }

        /// Gets a view of the text without the terminating null character.
        [[nodiscard]] constexpr std::string_view view() const
        {
            return {characters.data(), Size - 1};
        }

        std::array<char, Size> characters {};
    };

    /// Concatenates two StringLiterals at compile time.
    template<size_t LeftSize, size_t RightSize>
    constexpr StringLiteral<LeftSize + RightSize - 1> operator+(
        StringLiteral<LeftSize> const&  left,
        StringLiteral<RightSize> const& right
    )
    {
        StringLiteral<LeftSize + RightSize - 1> result;

        auto const [_, end_of_left] =
            std::ranges::copy(left.view(), result.characters.begin());
        std::ranges::copy(right.view(), end_of_left);

        return result;
    }
}

#endif
