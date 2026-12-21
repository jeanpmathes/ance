#ifndef TREE_CONVERSION_H
#define TREE_CONVERSION_H

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "generator/tree/Model.h"

namespace tree
{
    /// A node that can be converted easily into a node of the target tree.
    struct ConvertedNode
    {
        std::string         name;
        std::string         result_type;
        std::vector<Member> members;
    };

    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_ONLY_SERIALIZE(
        ConvertedNode,
        name,
        result_type,
        members
    )

    /// Describes a conversion from one tree into another.
    /// A conversion is generated as a visitor of the source tree, which produces nodes of the target tree.
    struct Conversion
    {
        std::string                source_name;
        std::string                target_name;
        std::string                class_name;
        std::vector<std::string>   visitor_arguments;
        std::vector<ConvertedNode> converted_nodes;
    };

    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_ONLY_SERIALIZE(
        Conversion,
        source_name,
        target_name,
        class_name,
        visitor_arguments,
        converted_nodes
    )

    /// Builds a conversion from the source tree to the target tree.
    /// Only matching nodes are converted.
    Conversion buildConversion(Model const& source, Model const& target);
}

#endif
