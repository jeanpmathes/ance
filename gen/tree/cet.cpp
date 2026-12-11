#include "tree/Definition.h"

namespace
{
    constexpr tree::Definition::Node Unit {"Unit"};
}

[[maybe_unused]] static tree::Definition cet =
    tree::Definition::create().node(Unit, "A unit of compilation.", [](auto&) {});
