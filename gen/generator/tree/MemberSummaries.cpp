#include "generator/tree/MemberSummaries.h"

#include <map>
#include <stdexcept>
#include <string>
#include <variant>

namespace
{
    tree::SummaryMode resolveStructuralSummary(tree::Member const& member)
    {
        switch (member.multiplicity)
        {
            case tree::Definition::Multiplicity::ONE:
                return tree::SummaryMode::OMIT;

            case tree::Definition::Multiplicity::ZERO_OR_ONE:
                return tree::SummaryMode::PRESENCE;

            case tree::Definition::Multiplicity::ZERO_OR_MORE:
                return tree::SummaryMode::COUNT;
        }

        throw std::invalid_argument("Unknown multiplicity");
    }

    tree::SummaryMode resolveMemberSummary(
        tree::Node const&                               node,
        tree::Member const&                             member,
        std::map<std::string, tree::Node const*> const& nodes_by_name
    )
    {
        auto const target_iterator = nodes_by_name.find(member.raw_type);
        if (member.kind == tree::MemberKind::ATTRIBUTE
            || target_iterator == nodes_by_name.end())
        {
            return tree::SummaryMode::VALUE;
        }

        tree::Node const& target = *target_iterator->second;

        if (member.kind == tree::MemberKind::REFERENCE)
        {
            if (target.is_abstract)
            {
                throw std::invalid_argument(
                    "Member '" + member.name + "' of node '" + node.name
                    + "' references the abstract node '" + target.name
                    + "', which has no brief summary"
                );
            }

            return tree::SummaryMode::BRIEF_SUMMARY;
        }

        if (target.brief_summary.has_value()
            && std::holds_alternative<tree::Definition::BriefSummaryFromFullSummary>(
                *target.brief_summary
            ))
        {
            return tree::SummaryMode::BRIEF_SUMMARY;
        }

        return resolveStructuralSummary(member);
    }
}

namespace tree
{
    void resolveMemberSummaries(Model& model)
    {
        std::map<std::string, Node const*> nodes_by_name;
        for (Node const& node : model.nodes)
        {
            nodes_by_name.emplace(node.name, &node);
        }

        for (Node& node : model.nodes)
        {
            for (Member& member : node.members)
            {
                member.summary_mode = resolveMemberSummary(node, member, nodes_by_name);
            }
        }
    }
}
