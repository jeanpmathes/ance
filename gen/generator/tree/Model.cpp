#include "generator/tree/Model.h"

#include <algorithm>
#include <array>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <variant>

#include "generator/tree/MemberSummaries.h"
#include "generator/utility/Strings.h"

namespace
{
    enum class IncludeKind
    {
        STANDARD,
        PROJECT
    };

    struct Include
    {
        IncludeKind      kind;
        std::string_view path;
    };

    struct AttributeSpecification
    {
        tree::Definition::AttributeType attribute_type;
        std::string_view                type;
        std::optional<Include>          include;
        tree::Transfer                  transfer;
    };

    constexpr std::array<AttributeSpecification, 13> ATTRIBUTE_SPECIFICATIONS {{
        {.attribute_type = tree::Definition::AttributeType::ACCESS_MODIFIER,
         .type           = "core::AccessModifier",
         .include =
             Include {.kind = IncludeKind::PROJECT, .path = "ance/core/AccessModifier.h"},
         .transfer = tree::Transfer::COPY_TRIVIAL},
        {.attribute_type = tree::Definition::AttributeType::EXECUTION_MODIFIER,
         .type           = "core::ExecutionModifier",
         .include =
             Include {
                 .kind = IncludeKind::PROJECT,
                 .path = "ance/core/ExecutionModifier.h"
             },
         .transfer = tree::Transfer::COPY_TRIVIAL},
        {.attribute_type = tree::Definition::AttributeType::IDENTIFIER,
         .type           = "core::Identifier",
         .include =
             Include {.kind = IncludeKind::PROJECT, .path = "ance/core/Identifier.h"},
         .transfer = tree::Transfer::MOVE},
        {.attribute_type = tree::Definition::AttributeType::ASSIGNER,
         .type           = "core::Assigner",
         .include =
             Include {.kind = IncludeKind::PROJECT, .path = "ance/core/Assigner.h"},
         .transfer = tree::Transfer::COPY_TRIVIAL},
        {.attribute_type = tree::Definition::AttributeType::LOCATION,
         .type           = "core::Location",
         .include =
             Include {.kind = IncludeKind::PROJECT, .path = "ance/core/Location.h"},
         .transfer = tree::Transfer::COPY},
        {.attribute_type = tree::Definition::AttributeType::STRING,
         .type           = "std::string",
         .include        = Include {.kind = IncludeKind::STANDARD, .path = "string"},
         .transfer       = tree::Transfer::MOVE},
        {.attribute_type = tree::Definition::AttributeType::BOOL,
         .type           = "bool",
         .include        = std::nullopt,
         .transfer       = tree::Transfer::COPY_TRIVIAL},
        {.attribute_type = tree::Definition::AttributeType::SIZE,
         .type           = "std::size_t",
         .include        = Include {.kind = IncludeKind::STANDARD, .path = "cstddef"},
         .transfer       = tree::Transfer::COPY_TRIVIAL},
        {.attribute_type = tree::Definition::AttributeType::PRECISION,
         .type           = "core::Precision",
         .include =
             Include {.kind = IncludeKind::PROJECT, .path = "ance/core/Precision.h"},
         .transfer = tree::Transfer::COPY_TRIVIAL},
        {.attribute_type = tree::Definition::AttributeType::UNARY_OPERATOR,
         .type           = "core::UnaryOperator",
         .include =
             Include {.kind = IncludeKind::PROJECT, .path = "ance/core/UnaryOperator.h"},
         .transfer = tree::Transfer::COPY_TRIVIAL},
        {.attribute_type = tree::Definition::AttributeType::BINARY_OPERATOR,
         .type           = "core::BinaryOperator",
         .include =
             Include {.kind = IncludeKind::PROJECT, .path = "ance/core/BinaryOperator.h"},
         .transfer = tree::Transfer::COPY_TRIVIAL},
        {.attribute_type = tree::Definition::AttributeType::VARIABILITY_MODIFIER,
         .type           = "core::VariabilityModifier",
         .include =
             Include {
                 .kind = IncludeKind::PROJECT,
                 .path = "ance/core/VariabilityModifier.h"
             },
         .transfer = tree::Transfer::COPY_TRIVIAL},
        {.attribute_type = tree::Definition::AttributeType::OCCURRENCE,
         .type           = "core::Occurrence",
         .include =
             Include {.kind = IncludeKind::PROJECT, .path = "ance/core/Occurrence.h"},
         .transfer = tree::Transfer::COPY_TRIVIAL},
    }};

    // todo: document: records that the external type must be forward declared; a name like "a::B" declares class B inside namespace a
    void declareExternal(std::string const& type_name, tree::Model& model)
    {
        std::size_t const separator = type_name.rfind("::");

        if (separator == std::string::npos)
        {
            model.external_forward_declarations.insert({.scope = "", .name = type_name});
            return;
        }

        model.external_forward_declarations.insert(
            {.scope = type_name.substr(0, separator),
             .name  = type_name.substr(separator + 2)}
        );
    }

    std::vector<std::string> splitLines(std::string const& text)
    {
        std::vector<std::string> lines;

        std::istringstream stream(text);
        std::string        line;

        while (std::getline(stream, line))
        {
            lines.push_back(line);
        }

        return lines;
    }

    tree::Member convertAttributeMember(
        tree::Definition::AttributeDefinition const& definition,
        tree::Model&                                 model
    )
    {
        auto const iterator = std::ranges::find_if(
            ATTRIBUTE_SPECIFICATIONS,
            [&](AttributeSpecification const& specification) {
                return specification.attribute_type == definition.type;
            }
        );

        if (iterator == ATTRIBUTE_SPECIFICATIONS.end())
        {
            throw std::invalid_argument("Unknown attribute type");
        }

        if (iterator->include.has_value())
        {
            switch (iterator->include->kind)
            {
                case IncludeKind::STANDARD:
                    model.standard_includes.emplace(iterator->include->path);
                    break;

                case IncludeKind::PROJECT:
                    model.project_includes.emplace(iterator->include->path);
                    break;
            }
        }

        std::string const raw_type(iterator->type);

        switch (definition.multiplicity)
        {
            case tree::Definition::Multiplicity::ONE:
                return {
                    .name     = definition.name,
                    .type     = raw_type,
                    .raw_type = raw_type,
                    .kind     = tree::MemberKind::ATTRIBUTE,
                    .transfer = iterator->transfer
                };

            case tree::Definition::Multiplicity::ZERO_OR_ONE:
                model.project_includes.insert("ance/utility/Containers.h");
                return {
                    .name         = definition.name,
                    .type         = "utility::Optional<" + raw_type + ">",
                    .raw_type     = raw_type,
                    .kind         = tree::MemberKind::ATTRIBUTE,
                    .transfer     = tree::Transfer::MOVE,
                    .multiplicity = definition.multiplicity
                };

            case tree::Definition::Multiplicity::ZERO_OR_MORE:
                throw std::invalid_argument(
                    "Attribute '" + definition.name + "' cannot have multiple values"
                );
        }

        throw std::invalid_argument("Unknown multiplicity");
    }

    tree::Member convertOwnedMember(
        tree::Definition::OwnedMemberDefinition const& definition,
        tree::Model&                                   model
    )
    {
        std::string const type_name(definition.type.name);

        bool const is_child_node = !definition.type.is_external;
        if (!is_child_node)
        {
            declareExternal(type_name, model);
        }

        model.project_includes.insert("ance/utility/Owners.h");
        std::string const owner =
            definition.shared ? "utility::Shared" : "utility::Owned";
        std::string full_type;

        switch (definition.multiplicity)
        {
            case tree::Definition::Multiplicity::ONE:
                full_type = owner + "<" + type_name + ">";
                break;

            case tree::Definition::Multiplicity::ZERO_OR_ONE:
                model.project_includes.insert("ance/utility/Containers.h");
                full_type = "utility::Optional<" + owner + "<" + type_name + ">>";
                break;

            case tree::Definition::Multiplicity::ZERO_OR_MORE:
                model.project_includes.insert("ance/utility/Containers.h");
                full_type = "utility::List<" + owner + "<" + type_name + ">>";
                break;
        }

        return {
            .name         = definition.name,
            .type         = full_type,
            .raw_type     = type_name,
            .kind         = tree::MemberKind::OWNED,
            .transfer     = tree::Transfer::MOVE,
            .multiplicity = definition.multiplicity,
            .is_child     = is_child_node,
            .ownership =
                definition.shared ? tree::Ownership::SHARED : tree::Ownership::UNIQUE
        };
    }

    tree::Member convertReferenceMember(
        tree::Definition::ReferenceMemberDefinition const& definition,
        tree::Model&                                       model
    )
    {
        std::string const type_name(definition.type.name);

        if (definition.type.is_external)
        {
            declareExternal(type_name, model);
        }

        switch (definition.multiplicity)
        {
            case tree::Definition::Multiplicity::ONE:
            case tree::Definition::Multiplicity::ZERO_OR_ONE:
                return {
                    .name     = definition.name,
                    .type     = type_name,
                    .raw_type = type_name,
                    .kind     = tree::MemberKind::REFERENCE,
                    .transfer = definition.is_const ? tree::Transfer::REFERENCE
                                                    : tree::Transfer::MUTABLE_REFERENCE,
                    .multiplicity = definition.multiplicity
                };

            case tree::Definition::Multiplicity::ZERO_OR_MORE:
                model.standard_includes.insert("functional");
                model.project_includes.insert("ance/utility/Containers.h");
                return {
                    .name     = definition.name,
                    .type         = "utility::List<std::reference_wrapper<" + type_name
                                  + (definition.is_const ? " const" : "") + ">>",
                    .raw_type     = type_name,
                    .kind     = tree::MemberKind::REFERENCE,
                    .transfer = tree::Transfer::MOVE,
                    .multiplicity = definition.multiplicity
                };
        }

        throw std::invalid_argument("Unknown multiplicity");
    }

    std::vector<tree::Member> convertMembers(
        tree::Definition::NodeDefinition const& node_definition,
        tree::Model&                            model
    )
    {
        std::vector<tree::Member> members;

        for (tree::Definition::MemberDefinition const& member_definition :
             node_definition.members)
        {
            std::visit(
                [&]<typename DefinitionType>(DefinitionType const& definition) {
                    if constexpr (
                        std::is_same_v<
                            std::decay_t<DefinitionType>,
                            tree::Definition::AttributeDefinition>
                    )
                    {
                        members.push_back(convertAttributeMember(definition, model));
                    }
                    else if constexpr (
                        std::is_same_v<
                            std::decay_t<DefinitionType>,
                            tree::Definition::OwnedMemberDefinition>
                    )
                    {
                        members.push_back(convertOwnedMember(definition, model));
                    }
                    else if constexpr (
                        std::is_same_v<
                            std::decay_t<DefinitionType>,
                            tree::Definition::ReferenceMemberDefinition>
                    )
                    {
                        members.push_back(convertReferenceMember(definition, model));
                    }
                },
                member_definition
            );
        }

        for (tree::Member const& member : members)
        {
            if (member.transfer == tree::Transfer::MOVE)
            {
                model.standard_includes.insert("utility");
            }
        }

        return members;
    }

    std::vector<tree::Method> convertMethods(
        std::vector<tree::Definition::MethodDefinition> const& method_definitions
    )
    {
        std::vector<tree::Method> methods;

        for (tree::Definition::MethodDefinition const& definition : method_definitions)
        {
            methods.push_back(
                {.signature       = definition.signature,
                 .is_pure_virtual = definition.is_pure_virtual}
            );
        }

        return methods;
    }

    tree::Node buildConcreteNode(
        tree::Definition::NodeDefinition const& node_definition,
        std::size_t const                       base_node_index,
        tree::Model&                            model
    )
    {
        return {
            .name            = std::string(node_definition.node.name),
            .description     = splitLines(node_definition.description),
            .is_abstract     = false,
            .base_node_index = base_node_index,
            .category_index  = std::nullopt,
            .members         = convertMembers(node_definition, model),
            .methods         = convertMethods(node_definition.methods),
            .brief_summary   = node_definition.brief_summary
        };
    }
}

namespace tree
{
    Model buildModel(Definition::TreeDefinition const& tree)
    {
        Model model;
        model.name = tree.name;

        model.standard_includes.insert("type_traits");
        model.project_includes.insert("ance/core/Location.h");
        model.project_includes.insert("ance/core/TraceSummary.h");
        model.project_includes.insert("ance/utility/Empty.h");

        if (!tree.categories.empty())
        {
            model.standard_includes.insert("concepts");
            model.standard_includes.insert("utility");
        }

        model.nodes.push_back(
            {.name = "Node",
             .description =
                 {"Base class for all nodes in the " + utility::toUpperCase(tree.name)
                  + " tree."},
             .is_abstract     = true,
             .base_node_index = std::nullopt,
             .category_index  = std::nullopt,
             .members =
                 {{.name     = "location",
                   .type     = "core::Location",
                   .raw_type = "core::Location",
                   .kind     = MemberKind::ATTRIBUTE,
                   .transfer = Transfer::COPY}},
             .methods = {}}
        );

        for (Definition::NodeDefinition const& node_definition : tree.nodes)
        {
            model.top_level_node_indices.push_back(model.nodes.size());
            model.nodes.push_back(
                buildConcreteNode(node_definition, ROOT_NODE_INDEX, model)
            );
        }

        for (Definition::CategoryDefinition const& category_definition : tree.categories)
        {
            std::size_t const category_index  = model.categories.size();
            std::size_t const base_node_index = model.nodes.size();

            model.nodes.push_back(
                {.name            = std::string(category_definition.category.name),
                 .description     = splitLines(category_definition.description),
                 .is_abstract     = true,
                 .base_node_index = ROOT_NODE_INDEX,
                 .category_index  = category_index,
                 .members         = {},
                 .methods         = convertMethods(category_definition.methods)}
            );

            std::vector<std::size_t> node_indices;

            for (Definition::NodeDefinition const& node_definition :
                 category_definition.nodes)
            {
                node_indices.push_back(model.nodes.size());
                model.nodes.push_back(
                    buildConcreteNode(node_definition, base_node_index, model)
                );
            }

            model.categories.push_back(
                {.name                = std::string(category_definition.category.name),
                 .description         = category_definition.description,
                 .category_node_index = base_node_index,
                 .node_indices        = std::move(node_indices)}
            );
        }

        resolveMemberSummaries(model);

        return model;
    }

    bool isDirectRootSubtype(Node const& node)
    {
        return node.base_node_index == ROOT_NODE_INDEX;
    }

    std::string const& getVisitedTypeName(Model const& model, Node const& node)
    {
        if (isDirectRootSubtype(node)) return node.name;

        return model.nodes.at(node.base_node_index.value()).name;
    }
}
