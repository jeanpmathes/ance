#ifndef TREE_MATCHING_H
#define TREE_MATCHING_H

#include <functional>
#include <string_view>
#include <vector>

#include "generator/tree/Model.h"

namespace tree
{
    // todo: explain that the type must be a direct root subtype in both trees, so that both visitors have a visit method for it
    bool hasDirectRootSubtypeCounterpart(
        Model const&     source,
        Model const&     target,
        std::string_view type_name
    );

    // todo: explain the matching rule: same name, same parent, same members, every owned child uniquely owned and typed as a direct root subtype, and no references
    std::vector<std::reference_wrapper<Node const>> findMatchingNodes(
        Model const& source,
        Model const& target
    );
}

#endif
