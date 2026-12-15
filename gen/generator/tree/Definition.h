#ifndef TREE_DEFINITION_H
#define TREE_DEFINITION_H

#include "../Definition.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <nlohmann/json.hpp>

namespace tree
{
    /// Defines a node tree for which both all needed node structs and visitors are
    /// generated. A tree is a structure of nodes, where each node has members and
    /// methods. Nodes can own other nodes and reference nodes of the same tree.
    /// Nodes can also have attributes.
    /// An example of such a tree is the Abstract Syntax Tree (AST).
    class Definition : public ::Definition
    {
      public:
        struct CategoryBuilder;
        struct NodeBuilder;

        /// A handle for a type used in a tree: a node, a category, or an external
        /// type. Handles are declared before the tree is built, so that members can
        /// use them as types even before the node or category itself is defined.
        struct Type
        {
            std::string_view name;
            bool             is_external;

          protected:
            constexpr Type(std::string_view const type_name, bool const external)
                : name(type_name),
                  is_external(external)
            {}
        };

        /// A handle for a node, see Type.
        struct Node : Type
        {
            explicit constexpr Node(std::string_view const node_name)
                : Type(node_name, false)
            {}
        };

        /// A handle for a category, see Type.
        struct Category : Type
        {
            explicit constexpr Category(std::string_view const category_name)
                : Type(category_name, false)
            {}
        };

        /// A handle for a type that is not part of the tree, see Type.
        struct External : Type
        {
            explicit constexpr External(std::string_view const external_name)
                : Type(external_name, true)
            {}
        };

        struct
            TreeBuilder // todo: maybe there is a nicer way to write the builder and design the API
        {
            std::source_location location;

            std::vector<CategoryBuilder> categories = {};
            std::vector<NodeBuilder>     nodes      = {};

            TreeBuilder& category(
                Category const&                              category,
                std::string const&                           category_description,
                std::function<void(CategoryBuilder&)> const& builder
            );
            TreeBuilder& node(
                Node const&                              node,
                std::string const&                       node_description,
                std::function<void(NodeBuilder&)> const& builder
            );
        };

        struct MethodDefinition
        {
            std::string signature;
            bool        is_pure_virtual = false;
        };

        struct CategoryBuilder
        {
            Category    category;
            std::string description;

            std::vector<NodeBuilder>      nodes   = {};
            std::vector<MethodDefinition> methods = {};

            CategoryBuilder& node(
                Node const&                              node,
                std::string const&                       node_description,
                std::function<void(NodeBuilder&)> const& builder
            );
            CategoryBuilder& method(
                std::string const& signature,
                bool               is_pure_virtual = false
            );
        };

        enum class AttributeType
        {
            ACCESS_MODIFIER,
            EXECUTION_MODIFIER,
            IDENTIFIER,
            ASSIGNER,
            LOCATION,
            STRING,
            BOOL,
            SIZE,
            PRECISION,
            UNARY_OPERATOR,
            BINARY_OPERATOR,
            VARIABILITY_MODIFIER,
            INTRINSIC,
            OCCURRENCE
        };

        enum class Multiplicity
        {
            ONE,
            ZERO_OR_ONE,
            ZERO_OR_MORE
        };

        struct AttributeDefinition
        {
            AttributeType type;
            std::string   name;
            Multiplicity  multiplicity = Multiplicity::ONE;
        };

        struct OwnedMemberDefinition
        {
            Type         type;
            std::string  name;
            Multiplicity multiplicity = Multiplicity::ONE;
            bool         shared       = false;
        };

        using ContainerMemberDefinition = OwnedMemberDefinition;

        struct ReferenceMemberDefinition
        {
            Type         type;
            std::string  name;
            Multiplicity multiplicity = Multiplicity::ONE;
            bool         is_const     = true;
        };

        using MemberDefinition = std::variant<
            AttributeDefinition,
            OwnedMemberDefinition,
            ReferenceMemberDefinition>;

        struct BriefSummaryFromExpression
        {
            std::string expression;
        };

        struct BriefSummaryFromContext
        {
        };

        struct BriefSummaryFromFullSummary
        {
        };

        using BriefSummary = std::variant<
            BriefSummaryFromExpression,
            BriefSummaryFromContext,
            BriefSummaryFromFullSummary>;

        struct NodeBuilder
        {
            Node        node;
            std::string description;

            std::vector<MemberDefinition> members = {};
            std::vector<MethodDefinition> methods = {};

            std::optional<BriefSummary> brief_summary = std::nullopt;

            NodeBuilder& attribute(
                AttributeType      attribute_type,
                std::string const& attribute_name,
                Multiplicity       multiplicity = Multiplicity::ONE
            );
            NodeBuilder& owned(
                Type const&        owned_type,
                std::string const& owned_name,
                Multiplicity       multiplicity = Multiplicity::ONE,
                bool               shared       = false
            );
            NodeBuilder& container(
                Type const&        container_type,
                std::string const& container_name,
                Multiplicity       multiplicity = Multiplicity::ONE,
                bool               shared       = false
            );
            NodeBuilder& reference(
                Type const&        reference_type,
                std::string const& reference_name,
                Multiplicity       multiplicity = Multiplicity::ONE,
                bool               is_const     = true
            );
            NodeBuilder& method(std::string const& signature);

            NodeBuilder& briefSummary(std::string const& expression);
            NodeBuilder& briefSummaryFromContext();
            NodeBuilder& briefSummaryFromFullSummary();
        };

        explicit(false) Definition(TreeBuilder const& builder);

        static TreeBuilder create(
            std::source_location const& location = std::source_location::current()
        );

        void generate(std::filesystem::path const& output_root) const override;

      private:
        std::string           name_;
        std::filesystem::path directory_;

        TreeBuilder builder_;
    };

    NLOHMANN_JSON_SERIALIZE_ENUM(
        Definition::Multiplicity,
        {{Definition::Multiplicity::ONE, "ONE"},
         {Definition::Multiplicity::ZERO_OR_ONE, "ZERO_OR_ONE"},
         {Definition::Multiplicity::ZERO_OR_MORE, "ZERO_OR_MORE"}}
    )
}

#endif
