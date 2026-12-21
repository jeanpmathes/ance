#include "generator/tree/Validation.h"

#include <algorithm>
#include <iterator>
#include <optional>
#include <set>
#include <string_view>
#include <type_traits>
#include <utility>

#include "generator/tree/Extensions.h"

namespace
{
    /// Gets all types that are defined in the tree, in definition order.
    std::vector<tree::Definition::Type> getDefinedTypes(
        tree::Definition::TreeDefinition const& tree
    )
    {
        std::vector<tree::Definition::Type> types;

        for (auto const& node : tree.nodes)
        {
            types.push_back(node.node);
        }

        for (auto const& category : tree.categories)
        {
            types.push_back(category.category);

            for (auto const& node : category.nodes)
            {
                types.push_back(node.node);
            }
        }

        return types;
    }

    /// Gets all nodes of the tree, both top-level and within categories.
    std::vector<tree::Definition::NodeDefinition const*> getNodes(
        tree::Definition::TreeDefinition const& tree
    )
    {
        std::vector<tree::Definition::NodeDefinition const*> nodes;

        for (auto const& node : tree.nodes)
        {
            nodes.push_back(&node);
        }

        for (auto const& category : tree.categories)
        {
            for (auto const& node : category.nodes)
            {
                nodes.push_back(&node);
            }
        }

        return nodes;
    }

    /// Gets the type of a member, or nothing if the member is an attribute.
    std::optional<tree::Definition::Type> getMemberType(
        tree::Definition::MemberDefinition const& member
    )
    {
        return std::visit(
            []<typename DefinitionType>(DefinitionType const& definition)
                -> std::optional<tree::Definition::Type> {
                if constexpr (
                    std::is_same_v<DefinitionType, tree::Definition::AttributeDefinition>
                )
                {
                    return std::nullopt;
                }
                else
                {
                    return definition.type;
                }
            },
            member
        );
    }

    /// Gets the name of a member.
    std::string getMemberName(tree::Definition::MemberDefinition const& member)
    {
        return std::visit([](auto const& definition) { return definition.name; }, member);
    }

    /// Finds all types that are defined more than once, each reported once.
    std::vector<tree::TypeIssue> findMultipleDefinitions(
        tree::Definition::TreeDefinition const& tree
    )
    {
        std::set<std::string> defined_names;
        std::set<std::string> multiply_defined_names;

        for (tree::Definition::Type const& type : getDefinedTypes(tree))
        {
            auto const [_, is_first_definition] = defined_names.emplace(type.name);
            if (!is_first_definition)
            {
                multiply_defined_names.emplace(type.name);
            }
        }

        std::vector<tree::TypeIssue> issues;

        for (std::string const& type_name : multiply_defined_names)
        {
            issues.emplace_back(tree::MultipleDefinition {.type_name = type_name});
        }

        return issues;
    }

    /// Finds all members whose type is neither defined in the tree nor external.
    std::vector<tree::TypeIssue> findUndefinedTypes(
        tree::Definition::TreeDefinition const& tree
    )
    {
        std::vector<tree::TypeIssue> issues;

        std::set<std::string> defined_names;
        for (tree::Definition::Type const& type : getDefinedTypes(tree))
        {
            defined_names.emplace(type.name);
        }

        for (tree::Definition::NodeDefinition const* node : getNodes(tree))
        {
            for (tree::Definition::MemberDefinition const& member : node->members)
            {
                std::optional<tree::Definition::Type> const type = getMemberType(member);
                if (!type.has_value() || type->is_external) continue;

                std::string type_name(type->name);
                if (defined_names.contains(type_name)) continue;

                issues.emplace_back(
                    tree::UndefinedType {
                        .node_name   = std::string(node->node.name),
                        .member_name = getMemberName(member),
                        .type_name   = std::move(type_name)
                    }
                );
            }
        }

        return issues;
    }

    /// Finds all extensions of undefined categories.
    std::vector<tree::TypeIssue> findUndefinedExtensions(
        tree::Definition::TreeDefinition const& tree
    )
    {
        std::set<std::string_view> category_names;
        for (tree::Definition::CategoryDefinition const& category : tree.categories)
        {
            category_names.emplace(category.category.name);
        }

        std::vector<tree::TypeIssue> issues;

        for (tree::Definition::CategoryDefinition const& extension : tree.extensions)
        {
            if (category_names.contains(extension.category.name)) continue;

            issues.emplace_back(
                tree::UndefinedExtension {
                    .category_name = std::string(extension.category.name)
                }
            );
        }

        return issues;
    }

    /// Describes a single type issue.
    std::string describeTypeIssue(tree::TypeIssue const& issue)
    {
        return std::visit(
            []<typename IssueType>(IssueType const& concrete_issue) -> std::string {
                if constexpr (std::is_same_v<IssueType, tree::MultipleDefinition>)
                {
                    return "Type '" + concrete_issue.type_name
                         + "' is defined multiple times";
                }
                else if constexpr (std::is_same_v<IssueType, tree::UndefinedType>)
                {
                    return "Member '" + concrete_issue.member_name + "' of node '"
                         + concrete_issue.node_name + "' uses type '"
                         + concrete_issue.type_name + "', which is not defined";
                }
                else
                {
                    return "Category '" + concrete_issue.category_name
                         + "' is extended, but not defined";
                }
            },
            issue
        );
    }
}

namespace tree
{
    std::vector<TypeIssue> findTypeIssues(Definition::TreeDefinition const& tree)
    {
        Definition::TreeDefinition const extended_tree = applyExtensions(tree);

        std::vector<TypeIssue> issues = findMultipleDefinitions(extended_tree);
        std::ranges::move(findUndefinedTypes(extended_tree), std::back_inserter(issues));
        std::ranges::move(findUndefinedExtensions(tree), std::back_inserter(issues));

        return issues;
    }

    std::string describeTypeIssues(
        std::string const&            tree_name,
        std::vector<TypeIssue> const& issues
    )
    {
        std::string message = "Invalid tree '" + tree_name + "':";

        for (TypeIssue const& issue : issues)
        {
            message += "\n  " + describeTypeIssue(issue);
        }

        return message;
    }
}
