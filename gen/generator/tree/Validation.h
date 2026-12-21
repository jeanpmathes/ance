#ifndef TREE_VALIDATION_H
#define TREE_VALIDATION_H

#include <string>
#include <variant>
#include <vector>

#include "generator/tree/Definition.h"

namespace tree
{
    /// A type that is defined more than once in a tree.
    struct MultipleDefinition
    {
        std::string type_name;
    };

    /// A member whose type is neither defined in the tree nor external.
    struct UndefinedType
    {
        std::string node_name;
        std::string member_name;
        std::string type_name;
    };

    /// A category extension where no matching category is defined in the tree.
    struct UndefinedExtension
    {
        std::string category_name;
    };

    using TypeIssue = std::variant<MultipleDefinition, UndefinedType, UndefinedExtension>;

    /// Finds all issues with the types of a tree.
    std::vector<TypeIssue> findTypeIssues(Definition::TreeDefinition const& tree);

    /// Describes all type issues of a tree in a single message.
    std::string describeTypeIssues(
        std::string const&            tree_name,
        std::vector<TypeIssue> const& issues
    );
}

#endif
