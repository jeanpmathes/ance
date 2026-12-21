#include "generator/tree/Definition.h"

#include <filesystem>
#include <fstream>
#include <functional>
#include <ostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "generator/tree/Conversion.h"
#include "generator/tree/Emitter.h"
#include "generator/tree/Extensions.h"
#include "generator/tree/Model.h"
#include "generator/tree/Validation.h"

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
            .definition = {.category = category, .description = category_description}
        };

        builder(category_builder);

        definition.categories.emplace_back(std::move(category_builder.definition));

        return *this;
    }

    Definition::TreeBuilder& Definition::TreeBuilder::node(
        Node const&                              node,
        std::string const&                       node_description,
        std::function<void(NodeBuilder&)> const& builder
    )
    {
        NodeBuilder node_builder {
            .definition = {.node = node, .description = node_description}
        };

        builder(node_builder);

        definition.nodes.emplace_back(std::move(node_builder.definition));

        return *this;
    }

    Definition::TreeBuilder& Definition::TreeBuilder::extend(
        Category const&                              category,
        std::function<void(CategoryBuilder&)> const& builder
    )
    {
        CategoryBuilder extension_builder {.definition = {.category = category}};

        builder(extension_builder);

        definition.extensions.emplace_back(std::move(extension_builder.definition));

        return *this;
    }

    Definition::CategoryBuilder& Definition::CategoryBuilder::node(
        Node const&                              node,
        std::string const&                       node_description,
        std::function<void(NodeBuilder&)> const& builder
    )
    {
        NodeBuilder node_builder {
            .definition = {.node = node, .description = node_description}
        };

        builder(node_builder);

        definition.nodes.emplace_back(std::move(node_builder.definition));

        return *this;
    }

    Definition::CategoryBuilder& Definition::CategoryBuilder::method(
        std::string const& signature,
        bool const         is_pure_virtual
    )
    {
        definition.methods.push_back(
            {.signature = signature, .is_pure_virtual = is_pure_virtual}
        );

        return *this;
    }

    Definition::NodeBuilder& Definition::NodeBuilder::attribute(
        AttributeType const attribute_type,
        std::string const&  attribute_name,
        Multiplicity const  multiplicity
    )
    {
        definition.members.emplace_back(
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
        definition.members.emplace_back(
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
        definition.members.emplace_back(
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
        definition.methods.push_back({.signature = signature, .is_pure_virtual = false});

        return *this;
    }

    Definition::NodeBuilder& Definition::NodeBuilder::briefSummary(
        std::string const& expression
    )
    {
        definition.brief_summary = BriefSummaryFromExpression {.expression = expression};

        return *this;
    }

    Definition::NodeBuilder& Definition::NodeBuilder::briefSummaryFromContext()
    {
        definition.brief_summary = BriefSummaryFromContext {};

        return *this;
    }

    Definition::NodeBuilder& Definition::NodeBuilder::briefSummaryFromFullSummary()
    {
        definition.brief_summary = BriefSummaryFromFullSummary {};

        return *this;
    }

    Definition::Definition(TreeBuilder const& builder)
        : tree_(builder.definition),
          base_(builder.base),
          directory_(std::filesystem::path("ance") / tree_.name)
    {}

    Definition::TreeBuilder Definition::create(std::string const& tree_name)
    {
        return {.definition = {.name = tree_name}};
    }

    Definition::TreeBuilder Definition::create(
        std::string const& tree_name,
        Definition const&  base
    )
    {
        TreeBuilder builder {.definition = base.tree_, .base = base.tree_};

        builder.definition.name = tree_name;

        return builder;
    }

    void Definition::generate(std::filesystem::path const& output_root) const
    {
        std::vector<TypeIssue> const type_issues = findTypeIssues(tree_);
        if (!type_issues.empty())
        {
            throw std::invalid_argument(describeTypeIssues(tree_.name, type_issues));
        }

        Model const model = buildModel(applyExtensions(tree_));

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

        if (!base_.has_value()) return;

        Model const base_model = buildModel(applyExtensions(*base_));

        for (Conversion const& conversion :
             {buildConversion(model, base_model), buildConversion(base_model, model)})
        {
            std::filesystem::path const converter_directory =
                output_root / "ance" / conversion.source_name;
            std::filesystem::create_directories(converter_directory);

            writeFile(
                converter_directory / (conversion.class_name + ".h"),
                [&conversion](std::ostream& output) { emitConverter(conversion, output); }
            );
        }
    }
}
