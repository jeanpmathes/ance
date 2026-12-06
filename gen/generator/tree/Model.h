#ifndef TREE_MODEL_H
#define TREE_MODEL_H

#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include <nlohmann/json.hpp>

#include "Definition.h"

namespace tree
{
    enum class Transfer
    {
        COPY_TRIVIAL,
        COPY,
        MOVE,
        REFERENCE,
        MUTABLE_REFERENCE
    };

    NLOHMANN_JSON_SERIALIZE_ENUM(
        Transfer,
        {{Transfer::COPY_TRIVIAL, "COPY_TRIVIAL"},
         {Transfer::COPY, "COPY"},
         {Transfer::MOVE, "MOVE"},
         {Transfer::REFERENCE, "REFERENCE"},
         {Transfer::MUTABLE_REFERENCE, "MUTABLE_REFERENCE"}}
    )

    enum class MemberKind
    {
        ATTRIBUTE,
        OWNED,
        REFERENCE
    };

    NLOHMANN_JSON_SERIALIZE_ENUM(
        MemberKind,
        {{MemberKind::ATTRIBUTE, "ATTRIBUTE"},
         {MemberKind::OWNED, "OWNED"},
         {MemberKind::REFERENCE, "REFERENCE"}}
    )

    enum class SummaryMode
    {
        OMIT,
        VALUE,
        BRIEF_SUMMARY,
        PRESENCE,
        COUNT
    };

    NLOHMANN_JSON_SERIALIZE_ENUM(
        SummaryMode,
        {{SummaryMode::OMIT, "OMIT"},
         {SummaryMode::VALUE, "VALUE"},
         {SummaryMode::BRIEF_SUMMARY, "BRIEF_SUMMARY"},
         {SummaryMode::PRESENCE, "PRESENCE"},
         {SummaryMode::COUNT, "COUNT"}}
    )

    struct Member
    {
        std::string              name;
        std::string              type;
        std::string              raw_type;
        MemberKind               kind         = MemberKind::ATTRIBUTE;
        Transfer                 transfer     = Transfer::COPY;
        Definition::Multiplicity multiplicity = Definition::Multiplicity::ONE;
        bool                     is_child     = false;
        SummaryMode              summary_mode = SummaryMode::OMIT;
    };

    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(
        Member,
        name,
        type,
        raw_type,
        kind,
        transfer,
        multiplicity,
        is_child,
        summary_mode
    )

    struct Method
    {
        std::string signature;
        bool        is_pure_virtual = false;
    };

    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Method, signature, is_pure_virtual)

    inline void to_json(
        nlohmann::json&                               json,
        Definition::BriefSummaryFromExpression const& brief_summary
    )
    {
        json = {{"source", "EXPRESSION"}, {"expression", brief_summary.expression}};
    }

    inline void to_json(nlohmann::json& json, Definition::BriefSummaryFromContext const&)
    {
        json = {{"source", "CONTEXT"}};
    }

    inline void to_json(
        nlohmann::json& json,
        Definition::BriefSummaryFromFullSummary const&
    )
    {
        json = {{"source", "FULL_SUMMARY"}};
    }

    inline void to_json(
        nlohmann::json&                 json,
        Definition::BriefSummary const& brief_summary
    )
    {
        std::visit([&json](auto const& source) { to_json(json, source); }, brief_summary);
    }

    struct Node
    {
        std::string                             name;
        std::vector<std::string>                description;
        bool                                    is_abstract = false;
        std::optional<std::size_t>              base_node_index;
        std::optional<std::size_t>              category_index;
        std::vector<Member>                     members;
        std::vector<Method>                     methods;
        std::optional<Definition::BriefSummary> brief_summary = std::nullopt;
    };

    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_ONLY_SERIALIZE(
        Node,
        name,
        description,
        is_abstract,
        base_node_index,
        category_index,
        members,
        methods,
        brief_summary
    )

    struct Category
    {
        std::string              name;
        std::string              description;
        std::size_t              category_node_index;
        std::vector<std::size_t> node_indices;
    };

    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(
        Category,
        name,
        description,
        category_node_index,
        node_indices
    )

    struct Model
    {
        std::string              name;
        std::vector<Node>        nodes;
        std::vector<Category>    categories;
        std::vector<std::size_t> top_level_node_indices;
        std::set<std::string>    standard_includes;
        std::set<std::string>    project_includes;
        std::set<std::string>    external_forward_declarations;
    };

    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_ONLY_SERIALIZE(
        Model,
        name,
        nodes,
        categories,
        top_level_node_indices,
        standard_includes,
        project_includes,
        external_forward_declarations
    )

    constexpr std::size_t ROOT_NODE_INDEX = 0;

    Model buildModel(
        Definition::TreeBuilder const& builder,
        std::string const&             tree_name
    );
}

#endif
