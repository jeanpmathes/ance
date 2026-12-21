#include "generator/tree/Extensions.h"

#include <algorithm>
#include <iterator>
#include <string_view>

namespace
{
    /// Finds a category in the given tree by its name, or returns nullptr if no such category exists.
    tree::Definition::CategoryDefinition* findCategory(
        tree::Definition::TreeDefinition& tree,
        std::string_view const            category_name
    )
    {
        auto const match = std::ranges::find(
            tree.categories,
            category_name,
            [](tree::Definition::CategoryDefinition const& category) -> auto const& {
                return category.category.name;
            }
        );

        return match == tree.categories.end() ? nullptr : &*match;
    }
}

namespace tree
{
    Definition::TreeDefinition applyExtensions(Definition::TreeDefinition tree)
    {
        for (Definition::CategoryDefinition& extension : tree.extensions)
        {
            Definition::CategoryDefinition* category =
                findCategory(tree, extension.category.name);
            if (category == nullptr) continue;

            std::ranges::move(extension.nodes, std::back_inserter(category->nodes));
            std::ranges::move(extension.methods, std::back_inserter(category->methods));
        }

        tree.extensions.clear();

        return tree;
    }
}
