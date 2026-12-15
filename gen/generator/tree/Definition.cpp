#include "Definition.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <ostream>
#include <set>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "Emitter.h"
#include "Model.h"

namespace
{
    /// Safely writes to a file, throwing an exception if the file could not be opened.
    void writeFile(
        std::filesystem::path const&              file_path,
        std::function<void(std::ostream&)> const& emit
    )
    {
        std::ofstream output_file(file_path, std::ios::trunc);
        if (!output_file.is_open())
        {
            throw std::runtime_error(
                "Could not open file for writing: " + file_path.string()
            );
        }

        emit(output_file);
    }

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

    using TypeIssue = std::variant<MultipleDefinition, UndefinedType>;

    /// Gets all types that are defined in the tree, in definition order.
    std::vector<tree::Definition::Type> getDefinedTypes(
        tree::Definition::TreeBuilder const& builder
    )
    {
        std::vector<tree::Definition::Type> types;

        for (auto const& node : builder.nodes)
        {
            types.push_back(node.node);
        }

        for (auto const& category : builder.categories)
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
    std::vector<tree::Definition::NodeBuilder const*> getNodes(
        tree::Definition::TreeBuilder const& builder
    )
    {
        std::vector<tree::Definition::NodeBuilder const*> nodes;

        for (auto const& node : builder.nodes)
        {
            nodes.push_back(&node);
        }

        for (auto const& category : builder.categories)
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
    std::vector<TypeIssue> findMultipleDefinitions(
        tree::Definition::TreeBuilder const& builder
    )
    {
        std::set<std::string> defined_names;
        std::set<std::string> multiply_defined_names;

        for (tree::Definition::Type const& type : getDefinedTypes(builder))
        {
            auto const [_, is_first_definition] = defined_names.emplace(type.name);
            if (!is_first_definition)
            {
                multiply_defined_names.emplace(type.name);
            }
        }

        std::vector<TypeIssue> issues;

        for (std::string const& type_name : multiply_defined_names)
        {
            issues.emplace_back(MultipleDefinition {.type_name = type_name});
        }

        return issues;
    }

    /// Finds all members whose type is neither defined in the tree nor external.
    std::vector<TypeIssue> findUndefinedTypes(
        tree::Definition::TreeBuilder const& builder
    )
    {
        std::vector<TypeIssue> issues;

        std::set<std::string> defined_names;
        for (tree::Definition::Type const& type : getDefinedTypes(builder))
        {
            defined_names.emplace(type.name);
        }

        for (tree::Definition::NodeBuilder const* node : getNodes(builder))
        {
            for (tree::Definition::MemberDefinition const& member : node->members)
            {
                std::optional<tree::Definition::Type> const type = getMemberType(member);
                if (!type.has_value() || type->is_external) continue;

                std::string type_name(type->name);
                if (defined_names.contains(type_name)) continue;

                issues.emplace_back(
                    UndefinedType {
                        .node_name   = std::string(node->node.name),
                        .member_name = getMemberName(member),
                        .type_name   = std::move(type_name)
                    }
                );
            }
        }

        return issues;
    }

    /// Finds all issues with the types of a tree.
    std::vector<TypeIssue> findTypeIssues(tree::Definition::TreeBuilder const& builder)
    {
        std::vector<TypeIssue> issues = findMultipleDefinitions(builder);
        std::ranges::move(findUndefinedTypes(builder), std::back_inserter(issues));

        return issues;
    }

    /// Describes a single type issue.
    std::string describeTypeIssue(TypeIssue const& issue)
    {
        return std::visit(
            []<typename IssueType>(IssueType const& concrete_issue) -> std::string {
                if constexpr (std::is_same_v<IssueType, MultipleDefinition>)
                {
                    return "Type '" + concrete_issue.type_name
                         + "' is defined multiple times";
                }
                else
                {
                    return "Member '" + concrete_issue.member_name + "' of node '"
                         + concrete_issue.node_name + "' uses type '"
                         + concrete_issue.type_name + "', which is not defined";
                }
            },
            issue
        );
    }

    /// Describes all type issues of a tree in a single message.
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

namespace tree
{
    Definition::TreeBuilder& Definition::TreeBuilder::category(
        Category const&                              category,
        std::string const&                           category_description,
        std::function<void(CategoryBuilder&)> const& builder
    )
    {
        CategoryBuilder category_builder {
            .category    = category,
            .description = category_description
        };

        builder(category_builder);

        categories.emplace_back(std::move(category_builder));

        return *this;
    }

    Definition::TreeBuilder& Definition::TreeBuilder::node(
        Node const&                              node,
        std::string const&                       node_description,
        std::function<void(NodeBuilder&)> const& builder
    )
    {
        NodeBuilder node_builder {.node = node, .description = node_description};

        builder(node_builder);

        nodes.emplace_back(std::move(node_builder));

        return *this;
    }

    Definition::CategoryBuilder& Definition::CategoryBuilder::node(
        Node const&                              node,
        std::string const&                       node_description,
        std::function<void(NodeBuilder&)> const& builder
    )
    {
        NodeBuilder node_builder {.node = node, .description = node_description};

        builder(node_builder);

        nodes.emplace_back(std::move(node_builder));

        return *this;
    }

    Definition::CategoryBuilder& Definition::CategoryBuilder::method(
        std::string const& signature,
        bool const         is_pure_virtual
    )
    {
        methods.push_back({.signature = signature, .is_pure_virtual = is_pure_virtual});

        return *this;
    }

    Definition::NodeBuilder& Definition::NodeBuilder::attribute(
        AttributeType const attribute_type,
        std::string const&  attribute_name,
        Multiplicity const  multiplicity
    )
    {
        members.emplace_back(
            AttributeDefinition {
                .type         = attribute_type,
                .name         = attribute_name,
                .multiplicity = multiplicity
            }
        );

        return *this;
    }

    Definition::NodeBuilder& Definition::NodeBuilder::owned(
        Type const&        owned_type,
        std::string const& owned_name,
        Multiplicity const multiplicity,
        bool const         shared
    )
    {
        members.emplace_back(
            OwnedMemberDefinition {
                .type         = owned_type,
                .name         = owned_name,
                .multiplicity = multiplicity,
                .shared       = shared
            }
        );

        return *this;
    }

    Definition::NodeBuilder& Definition::NodeBuilder::container(
        Type const&        container_type,
        std::string const& container_name,
        Multiplicity const multiplicity,
        bool const         shared
    )
    {
        return owned(container_type, container_name, multiplicity, shared);
    }

    Definition::NodeBuilder& Definition::NodeBuilder::reference(
        Type const&        reference_type,
        std::string const& reference_name,
        Multiplicity const multiplicity,
        bool const         is_const
    )
    {
        members.emplace_back(
            ReferenceMemberDefinition {
                .type         = reference_type,
                .name         = reference_name,
                .multiplicity = multiplicity,
                .is_const     = is_const
            }
        );

        return *this;
    }

    Definition::NodeBuilder& Definition::NodeBuilder::method(std::string const& signature)
    {
        methods.push_back({.signature = signature, .is_pure_virtual = false});

        return *this;
    }

    Definition::NodeBuilder& Definition::NodeBuilder::briefSummary(
        std::string const& expression
    )
    {
        brief_summary = BriefSummaryFromExpression {.expression = expression};

        return *this;
    }

    Definition::NodeBuilder& Definition::NodeBuilder::briefSummaryFromContext()
    {
        brief_summary = BriefSummaryFromContext {};

        return *this;
    }

    Definition::NodeBuilder& Definition::NodeBuilder::briefSummaryFromFullSummary()
    {
        brief_summary = BriefSummaryFromFullSummary {};

        return *this;
    }

    Definition::Definition(TreeBuilder const& builder) : builder_(builder)
    {
        std::filesystem::path const source_file = builder.location.file_name();

        name_      = source_file.stem().string();
        directory_ = std::filesystem::path("ance") / name_;
    }

    Definition::TreeBuilder Definition::create(std::source_location const& location)
    {
        return {.location = location};
    }

    void Definition::generate(std::filesystem::path const& output_root) const
    {
        std::vector<TypeIssue> const type_issues = findTypeIssues(builder_);
        if (!type_issues.empty())
        {
            throw std::invalid_argument(describeTypeIssues(name_, type_issues));
        }

        Model const model = buildModel(builder_, name_);

        std::filesystem::path const output_directory = output_root / directory_;
        std::filesystem::create_directories(output_directory);

        writeFile(output_directory / "Node.h", [&model](std::ostream& output) {
            emitHeader(model, output);
        });

        std::string const header_include = (directory_ / "Node.h").generic_string();
        writeFile(
            output_directory / "Node.generated.cpp",
            [&model, &header_include](std::ostream& output) {
                emitSource(model, header_include, output);
            }
        );
    }
}
