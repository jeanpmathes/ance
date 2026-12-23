#include "ance/bbt/intrinsics/Operation.h"

#include <ranges>

#include "ance/bbt/intrinsics/Intrinsics.h"

ance::bbt::intrinsics::Operation::Operation(size_t const index) : index_(index) {}

ance::core::Identifier ance::bbt::intrinsics::Operation::identifier() const
{
    return core::Identifier::make(toString(), core::Location::nowhere());
}

std::string ance::bbt::intrinsics::Operation::toString() const
{
    return std::string(visit([]<typename Intrinsic>() { return Intrinsic::name(); }));
}

std::optional<ance::bbt::intrinsics::Operation> ance::bbt::intrinsics::Operation::
    fromString(std::string const& name)
{
    for (size_t const index : std::views::iota(size_t {0}, All::size))
    {
        Operation const intrinsic(index);
        if (intrinsic.toString() == name) return intrinsic;
    }

    return std::nullopt;
}

std::ostream& ance::bbt::intrinsics::operator<<(
    std::ostream&    out,
    Operation const& intrinsic
)
{
    return out << intrinsic.toString();
}
