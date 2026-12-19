#ifndef TREE_DEFINITION_H
#define TREE_DEFINITION_H

#include "../Definition.h" // todo: get rid of ..

#include <filesystem>
#include <functional>
#include <optional>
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

        struct MethodDefinition
        {
            std::string signature;
            bool        is_pure_virtual = false;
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

        struct NodeDefinition
        {
            Node        node;
            std::string description;

            std::vector<MemberDefinition> members = {};
            std::vector<MethodDefinition> methods = {};

            std::optional<BriefSummary> brief_summary = std::nullopt;
        };

        struct CategoryDefinition
        {
            Category    category;
            std::string description;

            std::vector<NodeDefinition>   nodes   = {};
            std::vector<MethodDefinition> methods = {};
        };

        struct TreeDefinition
        {
            std::string name;

            std::vector<CategoryDefinition> categories = {};
            std::vector<NodeDefinition>     nodes      = {};

            std::vector<CategoryDefinition> extensions = {};
        };

        struct NodeBuilder
        {
            NodeDefinition definition;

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

        struct CategoryBuilder
        {
            CategoryDefinition definition;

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

        struct TreeBuilder
        {
            TreeDefinition                definition;
            std::optional<TreeDefinition> base = std::nullopt;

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

            /// Extends a category of the tree, e.g. one inherited from a base tree, with
            /// additional nodes and methods.
            TreeBuilder& extend(
                Category const&                              category,
                std::function<void(CategoryBuilder&)> const& builder
            );
        };

        explicit(false) Definition(TreeBuilder const& builder);

        /// Creates a builder for a new, empty tree.
        /// \param tree_name The name of the tree, which determines the output directory and namespace.
        static TreeBuilder create(std::string const& tree_name);

        /// Creates a builder for a new tree that inherits all nodes and categories of a base tree.
        /// \param tree_name The name of the tree, which determines the output directory and namespace.
        /// \param base The tree to inherit from. Must be fully defined.
        static TreeBuilder create(std::string const& tree_name, Definition const& base);

        void generate(std::filesystem::path const& output_root) const override;

      private:
        TreeDefinition                tree_;
        std::optional<TreeDefinition> base_;
        std::filesystem::path         directory_;
    };

    NLOHMANN_JSON_SERIALIZE_ENUM(
        Definition::Multiplicity,
        {{Definition::Multiplicity::ONE, "ONE"},
         {Definition::Multiplicity::ZERO_OR_ONE, "ZERO_OR_ONE"},
         {Definition::Multiplicity::ZERO_OR_MORE, "ZERO_OR_MORE"}}
    )
}

#endif
