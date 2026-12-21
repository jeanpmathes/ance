#include "generator/tree/Matching.h"

#include <algorithm>

namespace
{
    bool hasDirectRootSubtype(tree::Model const& model, std::string_view const name)
    {
        return std::ranges::any_of(model.nodes, [name](tree::Node const& node) {
            return tree::isDirectRootSubtype(node) && node.name == name;
        });
    }

    tree::Node const* findConcreteNode(
        tree::Model const&     model,
        std::string_view const name
    )
    {
        auto const match =
            std::ranges::find_if(model.nodes, [name](tree::Node const& node) {
                return !node.is_abstract && node.name == name;
            });

        return match == model.nodes.end() ? nullptr : &*match;
    }

    std::string const& getParentName(tree::Model const& model, tree::Node const& node)
    {
        return model.nodes.at(node.base_node_index.value()).name;
    }

    bool isTransferableMember(tree::Model const& source, tree::Member const& member)
    {
        switch (member.kind)
        {
            case tree::MemberKind::ATTRIBUTE:
                return true;

            case tree::MemberKind::OWNED:
                return member.is_child && member.ownership == tree::Ownership::UNIQUE
                    && hasDirectRootSubtype(source, member.raw_type);

            case tree::MemberKind::REFERENCE:
                return false;
        }

        return false;
    }

    bool isMatchingNode(
        tree::Model const& source,
        tree::Model const& target,
        tree::Node const&  source_node
    )
    {
        tree::Node const* target_node = findConcreteNode(target, source_node.name);
        if (target_node == nullptr) return false;

        if (getParentName(source, source_node) != getParentName(target, *target_node))
            return false;

        if (source_node.members != target_node->members) return false;

        return std::ranges::all_of(
            source_node.members,
            [&source](tree::Member const& member) {
                return isTransferableMember(source, member);
            }
        );
    }
}

namespace tree
{
    bool hasDirectRootSubtypeCounterpart(
        Model const&           source,
        Model const&           target,
        std::string_view const type_name
    )
    {
        return hasDirectRootSubtype(source, type_name)
            && hasDirectRootSubtype(target, type_name);
    }

    std::vector<std::reference_wrapper<Node const>> findMatchingNodes(
        Model const& source,
        Model const& target
    )
    {
        std::vector<std::reference_wrapper<Node const>> matching_nodes;

        for (Node const& node : source.nodes)
        {
            if (node.is_abstract || !isMatchingNode(source, target, node)) continue;

            matching_nodes.emplace_back(node);
        }

        return matching_nodes;
    }
}
