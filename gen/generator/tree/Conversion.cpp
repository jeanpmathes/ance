#include "generator/tree/Conversion.h"

#include <functional>
#include <string_view>

#include "generator/tree/Matching.h"
#include "generator/utility/Strings.h"

namespace
{
    std::string getResultType(
        tree::Model const&     source,
        tree::Model const&     target,
        std::string_view const type_name
    )
    {
        if (!tree::hasDirectRootSubtypeCounterpart(source, target, type_name))
            return "void";

        return "utility::Owned<" + target.name + "::" + std::string(type_name) + ">";
    }

    std::vector<std::string> getDirectRootSubtypeNames(tree::Model const& model)
    {
        std::vector<std::string> names;

        for (tree::Category const& category : model.categories)
        {
            names.push_back(category.name);
        }

        for (std::size_t const node_index : model.top_level_node_indices)
        {
            names.push_back(model.nodes.at(node_index).name);
        }

        return names;
    }

    std::vector<std::string> getVisitorArguments(
        tree::Model const& source,
        tree::Model const& target
    )
    {
        std::vector<std::string> arguments;

        for (std::string const& type_name : getDirectRootSubtypeNames(source))
        {
            arguments.push_back(getResultType(source, target, type_name));
        }

        return arguments;
    }

    std::vector<tree::ConvertedNode> getConvertedNodes(
        tree::Model const& source,
        tree::Model const& target
    )
    {
        std::vector<tree::ConvertedNode> converted_nodes;

        for (std::reference_wrapper<tree::Node const> const matching_node :
             tree::findMatchingNodes(source, target))
        {
            tree::Node const& node = matching_node.get();

            converted_nodes.push_back(
                {.name        = node.name,
                 .result_type = getResultType(
                     source,
                     target,
                     tree::getVisitedTypeName(source, node)
                 ),
                 .members = node.members}
            );
        }

        return converted_nodes;
    }
}

namespace tree
{
    Conversion buildConversion(Model const& source, Model const& target)
    {
        return {
            .source_name       = source.name,
            .target_name       = target.name,
            .class_name        = utility::toPascalCase(target.name) + "Converter",
            .visitor_arguments = getVisitorArguments(source, target),
            .converted_nodes   = getConvertedNodes(source, target)
        };
    }
}
