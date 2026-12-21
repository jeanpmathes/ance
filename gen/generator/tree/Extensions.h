#ifndef TREE_EXTENSIONS_H
#define TREE_EXTENSIONS_H

#include "generator/tree/Definition.h"

namespace tree
{
    /// Merges all extended categories of the passed tree into the categories of the tree and clears the extensions afterward.
    /// This is part of the extension mechanism, which allows to define a tree as a superset of another tree.
    Definition::TreeDefinition applyExtensions(Definition::TreeDefinition tree);
}

#endif
