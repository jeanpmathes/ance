#ifndef ANCE_BBT_SEGMENTER_IMPLEMENTATION_H
#define ANCE_BBT_SEGMENTER_IMPLEMENTATION_H

#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>

#include "ance/utility/Optional.h"
#include "ance/utility/Owners.h"

#include "ance/core/Reporter.h"

#include "ance/rst/Node.h"

#include "ance/bbt/Node.h"

namespace ance::bbt::segmentation
{
    class BaseBB
    {
      public:
        virtual ~BaseBB() = default;

        void enter(BaseBB& incoming);

        void push(utility::Owned<Statement> statement);

        utility::Owned<BasicBlock> createBlock(size_t id);

        [[nodiscard]] virtual utility::Owned<Link> createLink(
            std::span<utility::Owned<BasicBlock> const> blocks
        ) = 0;

        [[nodiscard]] bool isCreated() const;

        [[nodiscard]] size_t index() const;

        [[nodiscard]] bool hasCode() const;

        [[nodiscard]] bool isRelevantForReachability() const;

        [[nodiscard]] core::Location location() const;

        [[nodiscard]] virtual std::unordered_set<BaseBB*> successors() const = 0;

        std::tuple<BaseBB*, std::unordered_set<BaseBB*>> simplify();

        void prune();

        virtual void swap(
            std::reference_wrapper<BaseBB> original,
            std::reference_wrapper<BaseBB> replacement
        ) = 0;

      private:
        std::unordered_set<BaseBB*>              incoming_;
        utility::List<utility::Owned<Statement>> statements_;

        size_t id_ = 0;
    };

    class SimpleBB final : public BaseBB
    {
      public:
        SimpleBB()           = default;
        ~SimpleBB() override = default;

        explicit SimpleBB(utility::Owned<Statement> statement);

        void link(BaseBB& successor);

        [[nodiscard]] utility::Owned<Link> createLink(
            std::span<utility::Owned<BasicBlock> const> blocks
        ) override;

        [[nodiscard]] std::unordered_set<BaseBB*> successors() const override;

        void swap(
            std::reference_wrapper<BaseBB> original,
            std::reference_wrapper<BaseBB> replacement
        ) override;

      private:
        BaseBB* successor_ = nullptr;
    };

    class BranchBB final : public BaseBB
    {
      public:
        BranchBB()           = delete;
        ~BranchBB() override = default;

        BranchBB(
            Temporary const&      condition,
            BaseBB&               true_bb,
            BaseBB&               false_bb,
            core::Location const& source_location
        );

        [[nodiscard]] utility::Owned<Link> createLink(
            std::span<utility::Owned<BasicBlock> const> blocks
        ) override;

        [[nodiscard]] std::unordered_set<BaseBB*> successors() const override;

        void swap(
            std::reference_wrapper<BaseBB> original,
            std::reference_wrapper<BaseBB> replacement
        ) override;

      private:
        Temporary const&               condition_;
        std::reference_wrapper<BaseBB> true_;
        std::reference_wrapper<BaseBB> false_;

        core::Location source_location_;
    };

    class SwitchBB final : public BaseBB
    {
      public:
        SwitchBB()           = delete;
        ~SwitchBB() override = default;

        struct Case
        {
            Temporary const*               pattern;
            core::Location                 pattern_location;
            std::reference_wrapper<BaseBB> block;
            core::Location                 location;
        };

        SwitchBB(
            Temporary const&      condition,
            utility::List<Case>   cases,
            core::Location const& source_location
        );

        [[nodiscard]] utility::Owned<Link> createLink(
            std::span<utility::Owned<BasicBlock> const> blocks
        ) override;

        [[nodiscard]] std::unordered_set<BaseBB*> successors() const override;

        void swap(
            std::reference_wrapper<BaseBB> original,
            std::reference_wrapper<BaseBB> replacement
        ) override;

      private:
        Temporary const&    condition_;
        utility::List<Case> cases_;

        core::Location source_location_;
    };

    class ReturnBB final : public BaseBB
    {
      public:
        ReturnBB()           = delete;
        ~ReturnBB() override = default;

        explicit ReturnBB(core::Location const& source_location);

        [[nodiscard]] utility::Owned<Link> createLink(
            std::span<utility::Owned<BasicBlock> const> blocks
        ) override;

        [[nodiscard]] std::unordered_set<BaseBB*> successors() const override;

        void swap(
            std::reference_wrapper<BaseBB> original,
            std::reference_wrapper<BaseBB> replacement
        ) override;

      private:
        core::Location source_location_;
    };

    struct Segment
    {
        std::reference_wrapper<SimpleBB> entry;
        std::reference_wrapper<SimpleBB> exit;
    };

    struct Result
    {
        utility::List<utility::Owned<BaseBB>> blocks = {};
        Segment                               segment;
    };

    class RET final : public rst::Visitor<Result, Result, Result>
    {
      public:
        using Visitor::visit;

        RET(core::Reporter& reporter, TypeContext& type_context, size_t& lambda_counter);
        ~RET() override = default;

        struct BlockOutput
        {
            static constexpr bool diagnostic_parameter = true;

            bool   created;
            size_t index;
            bool   has_code;

            friend std::ostream& operator<<(std::ostream& out, BlockOutput const& self)
            {
                out << "BB{";

                if (self.created)
                {
                    out << "index=" << self.index;
                }
                else
                {
                    out << "index=uncreated";
                }

                out << ", has_code=" << self.has_code << "}";

                return out;
            }
        };

        [[nodiscard]] static BlockOutput block(BaseBB const& base_bb);

        class Builder final
        {
          public:
            explicit Builder(RET& ret);

            template<typename StatementType, typename... Args>
            StatementType& addStatement(Args&&... args)
            {
                utility::Owned<StatementType> inner =
                    utility::makeOwned<StatementType>(std::forward<Args>(args)...);
                StatementType& inner_ref = *inner;

                utility::Owned<SimpleBB> block =
                    utility::makeOwned<SimpleBB>(std::move(inner));
                std::reference_wrapper block_ref = *block;
                blocks_.emplace_back(std::move(block));

                link(exit_.value(), block_ref);
                exit_ = block_ref;

                return inner_ref;
            }

            Temporary& addTemporary(std::string id, core::Location const& location);

            void addAccess(
                core::Identifier const& identifier,
                Temporary const&        target,
                core::Location const&   location
            );

            void addSegmented(rst::Statement const& statement);

            void addSegmented(
                rst::Expression const& expression,
                Temporary const&       destination
            );

            template<typename BlockType, typename... Args>
            BlockType& addSpecialBlock(Args&&... args)
            {
                utility::Owned<BlockType> block =
                    utility::makeOwned<BlockType>(std::forward<Args>(args)...);
                BlockType& ref = *block;
                blocks_.emplace_back(std::move(block));

                link(exit_.value(), ref);
                addDisconnectedBlock();

                return ref;
            }

            void addDisconnectedBlock();

            void addDisconnectedBlock(utility::Owned<SimpleBB> block);

            [[nodiscard]] std::reference_wrapper<SimpleBB> getEntry() const;

            [[nodiscard]] std::reference_wrapper<SimpleBB> getExit() const;

            Result take();

          private:
            RET& ret_;

            utility::List<utility::Owned<BaseBB>> blocks_ = {};

            utility::Optional<std::reference_wrapper<SimpleBB>> entry_ = {};
            utility::Optional<std::reference_wrapper<SimpleBB>> exit_  = {};
        };

        utility::Owned<Flows> apply(rst::File const& file);

        utility::Owned<Flow> apply(rst::Declaration const& declaration);

        template<typename Segmentable>
        utility::Owned<Flow> apply(
            Segmentable const& segmentable,
            bool               is_function,
            std::string        id
        );

        std::reference_wrapper<BaseBB> simplify(std::reference_wrapper<BaseBB> entry);

        static void link(
            std::reference_wrapper<SimpleBB> from,
            std::reference_wrapper<BaseBB>   to
        );

        Segment segment(rst::Declaration const& declaration);

        Segment segment(rst::Statement const& statement);

        Segment segment(
            utility::Optional<utility::Owned<rst::Statement>> const& statement
        );

        Segment segment(rst::Expression const& expression, Temporary const& destination);

        [[nodiscard]] Temporary const& destination() const;

        void storeBlocks(utility::List<utility::Owned<BaseBB>>&& blocks);

        void storeBlocks(Result&& result);

        Result createEmptyResult();

      protected:
        using Visitor::doVisit;

        template<typename NodeType>
        void traceVisit(
            core::DiagnosticDefinition const& definition,
            std::string_view                  kind,
            NodeType const&                   node
        );

        void preVisit(rst::Declaration const& declaration) override;
        void preVisit(rst::Statement const& statement) override;
        void preVisit(rst::Expression const& expression) override;

        void doVisit(rst::File const&) override;

        Result doVisit(rst::RunnableDeclaration const& runnable) override;
        Result doVisit(rst::NameDeclaration const& variable_declaration) override;

        Result doVisit(rst::ErrorStatement const& error_statement) override;

        template<typename Node, typename BuildInner>
        Result segmentInOrderedScope(Node const& node, BuildInner build_inner)
        {
            Builder builder(*this);

            auto& scope_enter =
                builder.addStatement<OrderedScopeEnter>(node.location.first());
            state_.scopes.emplace_back(&scope_enter);

            build_inner(builder, node);

            state_.scopes.pop_back();
            builder.addStatement<OrderedScopeExit>(scope_enter, node.location.last());

            return builder.take();
        }

        Result doVisit(rst::Block const& block) override;
        Result doVisit(rst::Independent const& independent) override;
        Result doVisit(rst::Assignment const& assignment) override;
        Result doVisit(rst::If const& if_statement) override;
        Result doVisit(rst::Loop const& loop) override;
        Result doVisit(rst::Break const& break_statement) override;
        Result doVisit(rst::Continue const& continue_statement) override;
        Result doVisit(rst::Match const& match) override;
        Result doVisit(rst::Return const& return_statement) override;
        Result doVisit(rst::Bind const& bind) override;
        Result doVisit(rst::Erase const& erase) override;
        Result doVisit(rst::Assert const& assert) override;

        Result doVisit(rst::ErrorExpression const& error) override;
        Result doVisit(rst::Intrinsic const& intrinsic) override;
        Result doVisit(rst::BlockExpression const& block_expression) override;
        Result doVisit(rst::Parenthesis const& parenthesis) override;
        Result doVisit(rst::Access const& access) override;
        Result doVisit(rst::Call const& call) override;
        Result doVisit(rst::Subscript const& subscript) override;
        Result doVisit(rst::Lambda const& lambda) override;
        Result doVisit(rst::UnitLiteral const& unit_literal) override;
        Result doVisit(rst::SizeLiteral const& size_literal) override;
        Result doVisit(rst::FloatingPointLiteral const& floating_point_literal) override;
        Result doVisit(rst::StringLiteral const& string_literal) override;
        Result doVisit(rst::BoolLiteral const& bool_literal) override;
        Result doVisit(rst::Here const& here) override;
        Result doVisit(rst::UnaryOperation const& unary_operation) override;
        Result doVisit(rst::BinaryOperation const& binary_operation) override;
        Result doVisit(rst::TypeOf const& type_of) override;
        Result doVisit(rst::ArrayTypeConstructor const& array_type) override;
        Result doVisit(rst::ArrayConstructor const& array_constructor) override;

        void doVisit(rst::MatchCase const&) override;
        void doVisit(rst::Parameter const&) override;

        struct Loop
        {
            std::reference_wrapper<SimpleBB> entry;
            std::reference_wrapper<SimpleBB> exit;
            size_t                           scope_depth = 0;
        };

      private:
        struct FlowState
        {
            utility::List<utility::Owned<BaseBB>> bbs;

            std::vector<Loop>                     loops  = {};
            std::vector<OrderedScopeEnter const*> scopes = {};

            bool is_function = false;

            std::map<std::string, size_t> temporary_name_counters;
        };

        FlowState        state_;
        Temporary const* current_destination_ = nullptr;

        core::Reporter& reporter_;
        TypeContext&    type_context_;
        size_t&         lambda_counter_;

        std::map<std::string, size_t> flow_name_counters_;
    };

    extern template utility::Owned<Flow> RET::apply<rst::Declaration>(
        rst::Declaration const& segmentable,
        bool                    is_function,
        std::string             id
    );

    extern template utility::Owned<Flow> RET::apply<rst::Statement>(
        rst::Statement const& segmentable,
        bool                  is_function,
        std::string           id
    );
}

#endif
