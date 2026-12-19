#include "Segmenter.h"

#include <expected>
#include <map>
#include <ranges>
#include <span>
#include <stack>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "ControlFlowAnalysis.h" // todo: set more strict include conventions
#include "Diagnostics.h"
#include "Grapher.h"
#include "Printer.h"
#include "Type.h"
#include "Value.h"
#include "ance/ast/Node.h"
#include "ance/bbt/Node.h"
#include "ance/core/Constants.h"
#include "ance/rst/Reducer.h"
#include "ance/rst/Node.h"

struct ance::bbt::Segmenter::Implementation
{
    class BaseBB
    {
      public:
        virtual ~BaseBB() = default;

        void enter(BaseBB& incoming)
        {
            incoming_.insert(&incoming);
        }

        void push(utility::Owned<Statement> statement)
        {
            statements_.emplace_back(std::move(statement));
        }

        utility::Owned<BasicBlock> createBlock(size_t id)
        {
            assert(id_ == 0);
            assert(id != 0);

            id_ = id;

            return utility::makeOwned<BasicBlock>(
                id,
                std::move(statements_),
                utility::makeOwned<ErrorLink>(core::Location::project()),
                location()
            );
        }

        [[nodiscard]] virtual utility::Owned<Link> createLink(
            std::span<utility::Owned<BasicBlock> const> blocks
        ) = 0;

        [[nodiscard]] bool isCreated() const
        {
            return id_ != 0;
        }

        [[nodiscard]] size_t index() const
        {
            return id_ - 1;
        }

        [[nodiscard]] bool hasCode() const
        {
            return !statements_.empty();
        }

        [[nodiscard]] bool isRelevantForReachability() const
        {
            for (auto const& statement : statements_)
            {
                if (statement->isRelevantForReachability())
                {
                    return true;
                }
            }

            return false;
        }

        [[nodiscard]] core::Location location() const
        {
            core::Location location = core::Location::project();

            if (!statements_.empty())
            {
                location = statements_[0]->location;

                for (auto const& statement : statements_)
                {
                    location.extend(statement->location);
                }
            }

            return location;
        }

        [[nodiscard]] virtual std::unordered_set<BaseBB*> successors() const = 0;

        std::tuple<BaseBB*, std::unordered_set<BaseBB*>> simplify()
        {
            std::unordered_set<BaseBB*> outgoing = successors();
            BaseBB*                     result   = this;

            if (outgoing.size() == 1)
            {
                BaseBB& target = **outgoing.begin();

                // We can only simplify if this is the only block entering the next (real) block, or if this block is unnecessary.

                if (target.incoming_.size() == 1 || statements_.empty())
                {
                    result = &target;

                    for (auto& incoming : incoming_)
                    {
                        incoming->swap(std::ref(*this), std::ref(target));
                    }

                    target.statements_.insert(
                        target.statements_.begin(),
                        std::make_move_iterator(statements_.begin()),
                        std::make_move_iterator(statements_.end())
                    );
                    statements_.clear();

                    target.incoming_.erase(this);
                    target.incoming_.insert(incoming_.begin(), incoming_.end());
                    incoming_.clear();

                    // todo: use virtual method to see if BB has inner code (e.g. condition in branch, match, etc.)
                    // todo: if such a block is simplified out, warn that the condition is not evaluated
                    // todo: this can happen if a match has only a default case
                }
            }

            return {result, outgoing};
        }

        void prune()
        {
            if (statements_.empty() && incoming_.empty())
            {
                for (auto& successor : successors())
                {
                    successor->incoming_.erase(this);
                }
            }
        }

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

        explicit SimpleBB(utility::Owned<Statement> statement)
        {
            push(std::move(statement));
        }

        void link(BaseBB& successor)
        {
            assert(successor_ == nullptr);
            successor_ = &successor;

            successor.enter(*this);
        }

        [[nodiscard]] utility::Owned<Link> createLink(
            std::span<utility::Owned<BasicBlock> const> const blocks
        ) override
        {
            if (successor_ == nullptr)
            {
                return utility::makeOwned<Return>(
                    core::Location::project()
                ); // todo: should not be here but in the correct block maybe?
            }

            return utility::makeOwned<Jump>(
                *blocks[successor_->index()],
                core::Location::project()
            );
        }

        [[nodiscard]] std::unordered_set<BaseBB*> successors() const override
        {
            std::unordered_set<BaseBB*> links;

            if (successor_ != nullptr) links.emplace(successor_);

            return links;
        }

        void swap(
            std::reference_wrapper<BaseBB> const original,
            std::reference_wrapper<BaseBB> const replacement
        ) override
        {
            if (successor_ == &original.get())
            {
                successor_ = &replacement.get();
            }
        }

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
        )
            : condition_(condition),
              true_(true_bb),
              false_(false_bb),
              source_location_(source_location)
        {
            true_.get().enter(*this);
            false_.get().enter(*this);
        }

        [[nodiscard]] utility::Owned<Link> createLink(
            std::span<utility::Owned<BasicBlock> const> blocks
        ) override
        {
            return utility::makeOwned<Branch>(
                condition_,
                *blocks[true_.get().index()],
                *blocks[false_.get().index()],
                source_location_
            );
        }

        [[nodiscard]] std::unordered_set<BaseBB*> successors() const override
        {
            std::unordered_set<BaseBB*> links;

            links.emplace(&true_.get());
            links.emplace(&false_.get());

            return links;
        }

        void swap(
            std::reference_wrapper<BaseBB> const original,
            std::reference_wrapper<BaseBB> const replacement
        ) override
        {
            if (&true_.get() == &original.get())
            {
                true_ = replacement;
            }

            if (&false_.get() == &original.get())
            {
                false_ = replacement;
            }
        }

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
            Temporary const*               pattern = nullptr;
            core::Location                 pattern_location;
            std::reference_wrapper<BaseBB> block;
            core::Location                 location;
        };

        SwitchBB(
            Temporary const&      condition,
            utility::List<Case>   cases,
            core::Location const& source_location
        )
            : condition_(condition),
              cases_(std::move(cases)),
              source_location_(source_location)
        {
            for (auto& current_case : cases_)
            {
                current_case.block.get().enter(*this);
            }
        }

        [[nodiscard]] utility::Owned<Link> createLink(
            std::span<utility::Owned<BasicBlock> const> blocks
        ) override
        {
            utility::List<utility::Owned<SwitchCase>> switch_cases;
            switch_cases.reserve(cases_.size());

            for (auto& [pattern, pattern_location, block, location] : cases_)
            {
                switch_cases.emplace_back(
                    utility::makeOwned<SwitchCase>(
                        pattern_location,
                        pattern,
                        *blocks[block.get().index()],
                        location
                    )
                );
            }

            return utility::makeOwned<Switch>(
                condition_,
                std::move(switch_cases),
                source_location_
            );
        }

        [[nodiscard]] std::unordered_set<BaseBB*> successors() const override
        {
            std::unordered_set<BaseBB*> links;

            for (auto& [pattern, pattern_location, block, location] : cases_)
            {
                links.emplace(&block.get());
            }

            return links;
        }

        void swap(
            std::reference_wrapper<BaseBB> const original,
            std::reference_wrapper<BaseBB> const replacement
        ) override
        {
            for (auto& current_case : cases_)
            {
                if (&current_case.block.get() == &original.get())
                {
                    current_case.block = replacement;
                }
            }
        }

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

        explicit ReturnBB(core::Location const& source_location)
            : source_location_(source_location)
        {}

        [[nodiscard]] utility::Owned<Link> createLink(
            std::span<utility::Owned<BasicBlock> const>
        ) override
        {
            return utility::makeOwned<Return>(core::Location::project());
        }

        [[nodiscard]] std::unordered_set<BaseBB*> successors() const override
        {
            return {};
        }

        void swap(
            std::reference_wrapper<BaseBB> const,
            std::reference_wrapper<BaseBB> const
        ) override
        {
            // Nothing to do.
        }

      private:
        core::Location source_location_;
    };

    struct Result
    {
        utility::List<utility::Owned<BaseBB>> blocks = {};
        std::reference_wrapper<SimpleBB>      entry;
        std::reference_wrapper<SimpleBB>      exit;
    };

    class RET final : public rst::Visitor<Result, Result, Result>
    {
      public:
        using Visitor::visit;

        RET(core::Reporter& reporter, TypeContext& type_context, size_t& lambda_counter)
            : reporter_(reporter),
              type_context_(type_context),
              lambda_counter_(lambda_counter)
        {}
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

        [[nodiscard]] static BlockOutput block(BaseBB const& base_bb)
        {
            return {
                .created  = base_bb.isCreated(),
                .index    = base_bb.isCreated() ? base_bb.index() : 0,
                .has_code = base_bb.hasCode()
            };
        }

        class Builder final
        {
          public:
            explicit Builder(RET& ret) : ret_(ret)
            {
                utility::Owned<SimpleBB> block = utility::makeOwned<SimpleBB>();

                entry_ = std::ref(*block);
                exit_  = entry_;

                blocks_.emplace_back(std::move(block));
            }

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

            Temporary& addTemporary(std::string id, core::Location const& location)
            {
                size_t&     counter      = ret_.state_.temporary_name_counters[id];
                std::string temporary_id = std::format("{}'{}", id, counter++);

                return addStatement<Temporary>(std::move(temporary_id), location);
            }

            void addAccess(
                core::Identifier const& identifier,
                Temporary const&        target,
                core::Location const&   location
            )
            {
                auto& scope_tmp = addTemporary("Access_Scope", location);
                addStatement<CurrentScope>(scope_tmp, location);

                auto& identifier_tmp = addTemporary("Access_Identifier", location);
                addStatement<Constant>(
                    Identifier::make(identifier, ret_.type_context_),
                    identifier_tmp,
                    location
                );

                auto& resolved_tmp = addTemporary("Access_Resolved", location);
                {
                    utility::List<std::reference_wrapper<Temporary const>> args;
                    args.emplace_back(scope_tmp);
                    args.emplace_back(identifier_tmp);
                    addStatement<Intrinsic>(
                        core::Intrinsic::RESOLVE,
                        std::move(args),
                        resolved_tmp,
                        location
                    );
                }

                addStatement<Access>(resolved_tmp, target, location);
            }

            void addSegmented(rst::Statement const& statement)
            {
                auto [result_entry, result_exit] = ret_.segment(statement);

                link(exit_.value(), result_entry);
                exit_ = result_exit;
            }

            void addSegmented(
                rst::Expression const& expression,
                Temporary const&       destination
            )
            {
                auto [result_entry, result_exit] = ret_.segment(expression, destination);

                link(exit_.value(), result_entry);
                exit_ = result_exit;
            }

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

            void addDisconnectedBlock()
            {
                addDisconnectedBlock(utility::makeOwned<SimpleBB>());
            }

            void addDisconnectedBlock(utility::Owned<SimpleBB> block)
            {
                std::reference_wrapper block_ref = *block;

                blocks_.emplace_back(std::move(block));
                exit_ = block_ref;
            }

            [[nodiscard]] std::reference_wrapper<SimpleBB> getEntry() const
            {
                assert(entry_.hasValue());
                return entry_.value();
            }

            [[nodiscard]] std::reference_wrapper<SimpleBB> getExit() const
            {
                assert(exit_.hasValue());
                return exit_.value();
            }

            Result take()
            {
                assert(entry_.hasValue());
                assert(exit_.hasValue());

                return Result {
                    .blocks = std::move(blocks_),
                    .entry  = entry_.value(),
                    .exit   = exit_.value()
                };
            }

          private:
            RET& ret_;

            utility::List<utility::Owned<BaseBB>> blocks_ = {};

            utility::Optional<std::reference_wrapper<SimpleBB>> entry_ = {};
            utility::Optional<std::reference_wrapper<SimpleBB>> exit_  = {};
        };

        utility::Owned<Flows> apply(rst::File const& file)
        {
            utility::List<utility::Owned<Flow>> flows;

            for (auto const& declaration : file.declarations)
            {
                flows.emplace_back(apply(*declaration));
            }

            return utility::makeOwned<Flows>(std::move(flows), file.location);
        }

        utility::Owned<Flow> apply(rst::Declaration const& declaration)
        {
            return apply(declaration, false, declaration.displayName());
        }

        template<typename Segmentable>
        utility::Owned<Flow> apply(
            Segmentable const& segmentable,
            bool               is_function,
            std::string        id
        )
        {
            reporter_.trace(diagnostics::SegmentFlowEnter, core::Location::nowhere())
                << "apply enter {id=" << id << ", is_function=" << is_function << "}";

            FlowState previous_state = std::move(state_);

            state_ = {};

            utility::Owned<SimpleBB> entry_block = utility::makeOwned<SimpleBB>();
            std::reference_wrapper   entry       = *entry_block;

            state_.bbs.emplace_back(std::move(entry_block));

            state_.is_function = is_function;

            auto [segmentable_entry, segmentable_exit] = segment(segmentable);

            utility::Owned<SimpleBB>     exit_block = utility::makeOwned<SimpleBB>();
            std::reference_wrapper const exit       = *exit_block;

            link(entry, segmentable_entry);
            link(segmentable_exit, exit);

            std::reference_wrapper<BaseBB> const current_entry = simplify(entry);

            utility::List<utility::Owned<BasicBlock>>     basic_blocks;
            utility::List<std::reference_wrapper<BaseBB>> converted;

            std::stack<std::reference_wrapper<BaseBB>> unconverted;
            unconverted.emplace(current_entry);

            while (!unconverted.empty())
            {
                BaseBB& current = unconverted.top();
                unconverted.pop();

                if (current.isCreated()) continue;

                basic_blocks.emplace_back(current.createBlock(basic_blocks.size() + 1));
                converted.emplace_back(current);

                reporter_.trace(
                    diagnostics::SegmentCreateBlock,
                    core::Location::nowhere()
                ) << "apply create block "
                  << block(current);

                for (auto& successor : current.successors())
                {
                    if (!successor->isCreated())
                    {
                        unconverted.emplace(*successor);
                    }
                }
            }

            for (size_t const index : std::views::iota(size_t {0}, converted.size()))
            {
                BaseBB& current = converted[index].get();

                utility::Owned<Link> link = current.createLink(basic_blocks);
                basic_blocks[index]->link = std::move(link);

                reporter_.trace(diagnostics::SegmentCreateLink, core::Location::nowhere())
                    << "apply create link " << block(current);
            }

            BasicBlock& first_block = *basic_blocks[current_entry.get().index()];

            size_t&     counter = flow_name_counters_[id];
            std::string flow_id = std::format("{}'{}", id, counter++);

            state_ = std::move(previous_state);

            struct ReturnValueCounter final : DirectVisitor<size_t>
            {
              protected:
                using DirectVisitor::doVisit;

                size_t doVisit(SetReturnValue const&) override
                {
                    return 1;
                }
            };

            core::Occurrence const explicit_return_value_occurrence =
                analyzeControlFlow<ReturnValueCounter>(basic_blocks, first_block);

            utility::Owned<Flow> flow = utility::makeOwned<Flow>(
                std::move(basic_blocks),
                first_block,
                std::move(flow_id),
                explicit_return_value_occurrence,
                segmentable.location
            );

            reporter_.trace(diagnostics::SegmentFlowExit, core::Location::nowhere())
                << "apply exit {flow_id=" << flow->id()
                << ", count(block)=" << flow->blocks.size() << "}";

            return flow;
        }

        std::reference_wrapper<BaseBB> simplify(std::reference_wrapper<BaseBB> entry)
        {
            reporter_.trace(diagnostics::SegmentSimplifyEnter, core::Location::nowhere())
                << "simplify enter {entry=" << block(entry) << "}";

            for (auto& block : state_.bbs)
            {
                block.get()->prune();
            }

            std::unordered_set<BaseBB*>                simplified;
            std::stack<std::reference_wrapper<BaseBB>> to_simplify;
            to_simplify.emplace(entry);

            std::reference_wrapper<BaseBB> current_entry = entry;

            while (!to_simplify.empty())
            {
                BaseBB& current = to_simplify.top();
                to_simplify.pop();

                if (simplified.contains(&current)) continue;
                simplified.insert(&current);

                auto [result, successors] = current.simplify();

                if (&current == &current_entry.get())
                {
                    current_entry = *result;
                }

                for (auto& successor : successors)
                {
                    if (!simplified.contains(successor))
                    {
                        to_simplify.emplace(*successor);
                    }
                }
            }

            bool           has_unreachable_code       = false;
            core::Location first_unreachable_location = core::Location::project();

            for (auto& block : state_.bbs)
            {
                if (block.get()->isRelevantForReachability()
                    && !simplified.contains(block.get()))
                {
                    has_unreachable_code       = true;
                    first_unreachable_location = core::Location::getFirst(
                        first_unreachable_location,
                        block.get()->location()
                    );
                }
            }

            if (has_unreachable_code)
            {
                reporter_.warning(
                    diagnostics::UnreachableCode,
                    first_unreachable_location
                ) << "Unreachable code"
                  << core::Reporter::Label() << "this code cannot be reached";
            }

            reporter_.trace(diagnostics::SegmentSimplifyExit, core::Location::nowhere())
                << "simplify exit {entry=" << block(current_entry)
                << ", count(reachable_blocks)=" << simplified.size() << "}";

            return current_entry;
        }

        static void link(
            std::reference_wrapper<SimpleBB> const from,
            std::reference_wrapper<BaseBB> const   to
        )
        {
            assert(&from.get() != &to.get());

            from.get().link(to.get());
        }

        std::pair<std::reference_wrapper<SimpleBB>, std::reference_wrapper<SimpleBB>>
        segment(rst::Declaration const& declaration)
        {
            Result result = visit(declaration);
            storeBlocks(std::move(result.blocks));
            return {result.entry, result.exit};
        }

        std::pair<std::reference_wrapper<SimpleBB>, std::reference_wrapper<SimpleBB>>
        segment(rst::Statement const& statement)
        {
            Result result = visit(statement);
            storeBlocks(std::move(result.blocks));
            return {result.entry, result.exit};
        }

        std::pair<std::reference_wrapper<SimpleBB>, std::reference_wrapper<SimpleBB>>
        segment(utility::Optional<utility::Owned<rst::Statement>> const& statement)
        {
            if (statement.hasValue()) return segment(**statement);

            Result result = createEmptyResult();
            storeBlocks(std::move(result.blocks));
            return {result.entry, result.exit};
        }

        std::pair<std::reference_wrapper<SimpleBB>, std::reference_wrapper<SimpleBB>>
        segment(rst::Expression const& expression, Temporary const& destination)
        {
            Temporary const* const previous_destination = current_destination_;
            current_destination_                        = &destination;

            Result result = visit(expression);
            storeBlocks(std::move(result.blocks));

            current_destination_ = previous_destination;
            return {result.entry, result.exit};
        }

        [[nodiscard]] Temporary const& destination() const
        {
            assert(current_destination_ != nullptr);
            return *current_destination_;
        }

        void storeBlocks(utility::List<utility::Owned<BaseBB>>&& blocks)
        {
            state_.bbs.insert(
                state_.bbs.end(),
                std::make_move_iterator(blocks.begin()),
                std::make_move_iterator(blocks.end())
            );
        }

        void storeBlocks(Result&& result)
        {
            storeBlocks(std::move(result.blocks));
        }

        Result createEmptyResult()
        {
            Builder builder(*this);
            return builder.take();
        }

      protected:
        using Visitor::doVisit;

        template<typename NodeType>
        void traceVisit(
            core::DiagnosticDefinition const& definition,
            std::string_view const            kind,
            NodeType const&                   node
        )
        {
            if (!reporter_.isTraceEnabled()) return;

            reporter_.trace(definition, node.location)
                << "visit " << kind << " " << summarize(node);
        }

        void preVisit(rst::Declaration const& declaration) override
        {
            traceVisit(diagnostics::SegmentVisitDeclaration, "declaration", declaration);
        }

        void preVisit(rst::Statement const& statement) override
        {
            traceVisit(diagnostics::SegmentVisitStatement, "statement", statement);
        }

        void preVisit(rst::Expression const& expression) override
        {
            traceVisit(diagnostics::SegmentVisitExpression, "expression", expression);
        }

        void doVisit(rst::File const&) override
        {
            // See the respective apply method.
        }

        Result doVisit(rst::RunnableDeclaration const& runnable) override
        {
            Builder builder(*this);
            builder.addSegmented(*runnable.body);
            return builder.take();
        }

        Result doVisit(rst::NameDeclaration const& variable_declaration) override
        {
            Builder builder(*this);

            auto& type_tmp = builder.addTemporary(
                "NameDeclaration_Type",
                variable_declaration.type->location
            );
            builder.addSegmented(*variable_declaration.type, type_tmp);

            auto& value_tmp = builder.addTemporary(
                "NameDeclaration_Value",
                variable_declaration.location
            );
            if (variable_declaration.value.hasValue())
            {
                builder.addSegmented(**variable_declaration.value, value_tmp);
            }
            else
            {
                builder.addStatement<Default>(
                    type_tmp,
                    value_tmp,
                    variable_declaration.location
                );
            }

            auto& scope_tmp = builder.addTemporary(
                "NameDeclaration_Scope",
                variable_declaration.location
            );
            builder.addStatement<CurrentScope>(scope_tmp, variable_declaration.location);

            auto& identifier_tmp = builder.addTemporary(
                "NameDeclaration_Identifier",
                variable_declaration.location
            );
            builder.addStatement<Constant>(
                Identifier::make(variable_declaration.identifier, type_context_),
                identifier_tmp,
                variable_declaration.location
            );

            auto& is_variable_tmp = builder.addTemporary(
                "NameDeclaration_IsVariable",
                variable_declaration.location
            );
            builder.addStatement<Constant>(
                Bool::make(false, type_context_),
                is_variable_tmp,
                variable_declaration.location
            );

            auto& declared_tmp = builder.addTemporary(
                "NameDeclaration_Declared",
                variable_declaration.location
            );
            {
                utility::List<std::reference_wrapper<Temporary const>> args;
                args.emplace_back(scope_tmp);
                args.emplace_back(identifier_tmp);
                args.emplace_back(is_variable_tmp);
                args.emplace_back(type_tmp);
                builder.addStatement<Intrinsic>(
                    core::Intrinsic::DECLARE,
                    std::move(args),
                    declared_tmp,
                    variable_declaration.location
                );
            }

            auto& ref_tmp = builder.addTemporary(
                "NameDeclaration_Ref",
                variable_declaration.location
            );
            builder.addStatement<Access>(
                declared_tmp,
                ref_tmp,
                variable_declaration.location
            );
            builder
                .addStatement<Store>(ref_tmp, value_tmp, variable_declaration.location);

            return builder.take();
        }

        Result doVisit(rst::ErrorStatement const& error_statement) override
        {
            Builder builder(*this);

            builder.addStatement<ErrorStatement>(error_statement.location);

            return builder.take();
        }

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

        Result doVisit(rst::Block const& block) override
        {
            return segmentInOrderedScope(
                block,
                [](Builder& builder, rst::Block const& node) {
                    for (auto& statement : node.statements)
                    {
                        builder.addSegmented(*statement);
                    }
                }
            );
        }

        Result doVisit(rst::Independent const& independent) override
        {
            Builder builder(*this);

            auto& value_tmp = builder.addTemporary("Independent", independent.location);
            builder.addSegmented(*independent.expression, value_tmp);

            return builder.take();
        }

        Result doVisit(rst::Assignment const& assignment) override
        {
            Builder builder(*this);

            auto& target_tmp =
                builder.addTemporary("Assignment_Target", assignment.assignee->location);
            builder.addSegmented(*assignment.assignee, target_tmp);

            auto& value_tmp =
                builder.addTemporary("Assignment_Value", assignment.value->location);
            builder.addSegmented(*assignment.value, value_tmp);

            builder.addStatement<Store>(
                target_tmp,
                value_tmp,
                assignment.location
            ); // todo: pass assigner to this and use

            return builder.take();
        }

        Result doVisit(rst::If const& if_statement) override
        {
            Builder builder(*this);

            auto& condition_tmp =
                builder.addTemporary("If_Condition", if_statement.condition->location);
            builder.addSegmented(*if_statement.condition, condition_tmp);

            auto [true_entry, true_exit]   = segment(*if_statement.true_part);
            auto [false_entry, false_exit] = segment(if_statement.false_part);

            builder.addSpecialBlock<BranchBB>(
                condition_tmp,
                true_entry.get(),
                false_entry.get(),
                if_statement.location
            );

            link(true_exit, builder.getExit());
            link(false_exit, builder.getExit());

            return builder.take();
        }

        Result doVisit(rst::Loop const& loop) override
        {
            Builder builder(*this);

            builder.addDisconnectedBlock();

            std::reference_wrapper const entry = builder.getEntry();
            std::reference_wrapper const exit  = builder.getExit();

            state_.loops.emplace_back(
                Loop {.entry = entry, .exit = exit, .scope_depth = state_.scopes.size()}
            );

            auto [loop_entry, loop_exit] = segment(*loop.body);

            state_.loops.pop_back();

            link(entry, loop_entry);
            link(loop_exit, entry);

            return builder.take();
        }

        Result doVisit(rst::Break const& break_statement) override
        {
            if (state_.loops.empty())
            {
                reporter_.error(diagnostics::BreakOutsideLoop, break_statement.location)
                    << "Break statement outside of loop";

                return createEmptyResult();
            }

            Builder builder(*this);

            size_t const target_depth = state_.loops.back().scope_depth;
            for (OrderedScopeEnter const* const scope :
                 state_.scopes | std::views::drop(target_depth) | std::views::reverse)
            {
                builder.addStatement<OrderedScopeExit>(*scope, break_statement.location);
            }

            link(builder.getExit(), state_.loops.back().exit);

            builder.addDisconnectedBlock();

            return builder.take();
        }

        Result doVisit(rst::Continue const& continue_statement) override
        {
            if (state_.loops.empty())
            {
                reporter_.error(
                    diagnostics::ContinueOutsideLoop,
                    continue_statement.location
                ) << "Continue statement outside of loop";

                return createEmptyResult();
            }

            Builder builder(*this);

            size_t const target_depth = state_.loops.back().scope_depth;
            for (OrderedScopeEnter const* const scope :
                 state_.scopes | std::views::drop(target_depth) | std::views::reverse)
            {
                builder.addStatement<OrderedScopeExit>(
                    *scope,
                    continue_statement.location
                );
            }

            link(builder.getExit(), state_.loops.back().entry);

            builder.addDisconnectedBlock();

            return builder.take();
        }

        Result doVisit(rst::Match const& match) override
        {
            Builder builder(*this);

            auto& value_tmp = builder.addTemporary("Match_Value", match.value->location);
            builder.addSegmented(*match.value, value_tmp);

            utility::Owned<SimpleBB> match_end = utility::makeOwned<SimpleBB>();

            utility::List<SwitchBB::Case> cases;
            for (auto& match_case : match.cases)
            {
                Builder case_builder(*this);
                case_builder.addSegmented(*match_case->body);
                link(case_builder.getExit(), *match_end);

                bool has_patterns = false;
                for (auto& pattern : match_case->patterns)
                {
                    auto& pattern_tmp =
                        builder.addTemporary("Match_Pattern", pattern->location);
                    builder.addSegmented(*pattern, pattern_tmp);

                    cases.emplace_back(
                        &pattern_tmp,
                        pattern->location,
                        case_builder.getEntry(),
                        pattern->location
                    );

                    has_patterns = true;
                }

                if (!has_patterns)
                {
                    cases.emplace_back(
                        nullptr,
                        match_case->default_pattern_location,
                        case_builder.getEntry(),
                        match_case->location
                    );
                }

                storeBlocks(case_builder.take());
            }

            builder
                .addSpecialBlock<SwitchBB>(value_tmp, std::move(cases), match.location);
            builder.addDisconnectedBlock(std::move(match_end));

            return builder.take();
        }

        Result doVisit(rst::Return const& return_statement) override
        {
            if (!state_.is_function)
            {
                reporter_.error(
                    diagnostics::ReturnOutsideFunction,
                    return_statement.location
                ) << "Return statement outside of function";
            }

            Builder builder(*this);

            if (return_statement.value.hasValue())
            {
                auto& return_value_tmp = builder.addTemporary(
                    "Return_Value",
                    return_statement.value->get()->location
                );
                builder.addSegmented(**return_statement.value, return_value_tmp);

                builder.addStatement<SetReturnValue>(
                    return_value_tmp,
                    return_statement.location
                );
            }

            for (OrderedScopeEnter const* const scope :
                 state_.scopes | std::views::reverse)
            {
                builder.addStatement<OrderedScopeExit>(*scope, return_statement.location);
            }

            builder.addSpecialBlock<ReturnBB>(return_statement.location);

            return builder.take();
        }

        Result doVisit(rst::Bind const& bind) override
        {
            Builder builder(*this);

            auto& type_tmp = builder.addTemporary("Bind_Type", bind.type->location);
            builder.addSegmented(*bind.type, type_tmp);

            auto& value_tmp = builder.addTemporary("Bind_Value", bind.location);
            if (bind.value.hasValue())
            {
                builder.addSegmented(**bind.value, value_tmp);
            }
            else
            {
                builder.addStatement<Default>(type_tmp, value_tmp, bind.location);
            }

            auto& scope_tmp = builder.addTemporary("Bind_Scope", bind.location);
            builder.addStatement<CurrentScope>(scope_tmp, bind.location);

            auto& identifier_tmp = builder.addTemporary("Bind_Identifier", bind.location);
            builder.addStatement<Constant>(
                Identifier::make(bind.identifier, type_context_),
                identifier_tmp,
                bind.location
            );

            auto& is_variable_tmp =
                builder.addTemporary("Bind_IsVariable", bind.location);
            builder.addStatement<Constant>(
                Bool::make(bind.variability.isVariable(), type_context_),
                is_variable_tmp,
                bind.location
            );

            auto& declared_tmp = builder.addTemporary("Bind_Declared", bind.location);
            {
                utility::List<std::reference_wrapper<Temporary const>> args;
                args.emplace_back(scope_tmp);
                args.emplace_back(identifier_tmp);
                args.emplace_back(is_variable_tmp);
                args.emplace_back(type_tmp);
                builder.addStatement<Intrinsic>(
                    core::Intrinsic::DECLARE,
                    std::move(args),
                    declared_tmp,
                    bind.location
                );
            }

            auto& ref_tmp = builder.addTemporary("Bind_Ref", bind.location);
            builder.addStatement<Access>(declared_tmp, ref_tmp, bind.location);
            builder.addStatement<Store>(ref_tmp, value_tmp, bind.location);

            return builder.take();
        }

        Result doVisit(rst::Erase const& erase) override
        {
            Builder builder(*this);

            auto& identifier_tmp =
                builder.addTemporary("Erase_Identifier", erase.location);
            builder.addStatement<Constant>(
                Identifier::make(erase.identifier, type_context_),
                identifier_tmp,
                erase.location
            );

            auto& scope_tmp = builder.addTemporary("Erase_Scope", erase.location);
            builder.addStatement<CurrentScope>(scope_tmp, erase.location);

            {
                auto& discard_tmp = builder.addTemporary(
                    "Erase_Discard",
                    erase.location
                ); // todo: maybe there is a nicer way?

                utility::List<std::reference_wrapper<Temporary const>> args;
                args.emplace_back(scope_tmp);
                args.emplace_back(identifier_tmp);
                builder.addStatement<Intrinsic>(
                    core::Intrinsic::ERASE,
                    std::move(args),
                    discard_tmp,
                    erase.location
                );
            }

            return builder.take();
        }

        Result doVisit(rst::Assert const& assert) override
        {
            Builder builder(*this);

            auto& condition_tmp =
                builder.addTemporary("Assert_Condition", assert.condition->location);
            builder.addSegmented(*assert.condition, condition_tmp);

            builder.addStatement<Assert>(condition_tmp, assert.condition->location);

            return builder.take();
        }

        Result doVisit(rst::ErrorExpression const& error) override
        {
            Builder builder(*this);

            builder.addStatement<ErrorStatement>(error.location);

            return builder.take();
        }

        Result doVisit(rst::Intrinsic const& intrinsic) override
        {
            Builder builder(*this);

            auto& name_tmp =
                builder.addTemporary("Intrinsic_Name", intrinsic.name->location);
            builder.addSegmented(*intrinsic.name, name_tmp);

            utility::List<std::reference_wrapper<Temporary const>> arguments;
            arguments.emplace_back(name_tmp);

            for (size_t const index :
                 std::views::iota(size_t {0}, intrinsic.arguments.size()))
            {
                auto& argument_tmp = builder.addTemporary(
                    std::format("Intrinsic_Argument{}", index),
                    intrinsic.arguments[index]->location
                );
                builder.addSegmented(*intrinsic.arguments[index], argument_tmp);

                arguments.emplace_back(argument_tmp);
            }

            builder.addStatement<Intrinsic>(
                core::Intrinsic::CALL_INTRINSIC,
                std::move(arguments),
                destination(),
                intrinsic.location
            );

            return builder.take();
        }

        Result doVisit(rst::BlockExpression const& block_expression) override
        {
            return segmentInOrderedScope(
                block_expression,
                [this](Builder& builder, rst::BlockExpression const& node) {
                    for (auto& statement : node.statements)
                    {
                        builder.addSegmented(*statement);
                    }

                    if (!node.result.hasValue())
                    {
                        builder.addStatement<Constant>(
                            Unit::make(type_context_),
                            destination(),
                            node.location
                        );
                        return;
                    }

                    auto& result_tmp =
                        builder.addTemporary("BlockExpression_Result", node.location);
                    builder.addSegmented(**node.result, result_tmp);
                    builder.addStatement<Dereference>(
                        result_tmp,
                        destination(),
                        node.location
                    );
                }
            );
        }

        Result doVisit(rst::Parenthesis const& parenthesis) override
        {
            Builder builder(*this);

            builder.addSegmented(*parenthesis.contained, destination());

            return builder.take();
        }

        Result doVisit(rst::Access const& access) override
        {
            Builder builder(*this);

            builder.addAccess(access.identifier, destination(), access.location);

            return builder.take();
        }

        Result doVisit(rst::Call const& call) override
        {
            Builder builder(*this);

            auto& callee_tmp = builder.addTemporary("Call_Callee", call.callee->location);
            builder.addSegmented(*call.callee, callee_tmp);

            utility::List<std::reference_wrapper<Temporary const>> arguments;
            for (size_t const index : std::views::iota(size_t {0}, call.arguments.size()))
            {
                auto& argument_tmp = builder.addTemporary(
                    std::format("Call_Argument{}", index),
                    call.arguments[index]->location
                );
                builder.addSegmented(*call.arguments[index], argument_tmp);

                arguments.emplace_back(argument_tmp);
            }

            builder.addStatement<Call>(
                callee_tmp,
                std::move(arguments),
                destination(),
                call.location
            );

            return builder.take();
        }

        Result doVisit(rst::Subscript const& subscript) override
        {
            Builder builder(*this);

            auto& indexed_tmp =
                builder.addTemporary("Subscript_Indexed", subscript.indexed->location);
            builder.addSegmented(*subscript.indexed, indexed_tmp);

            auto& index_tmp =
                builder.addTemporary("Subscript_Index", subscript.index->location);
            builder.addSegmented(*subscript.index, index_tmp);

            builder.addStatement<Subscript>(
                indexed_tmp,
                index_tmp,
                destination(),
                subscript.location
            );

            return builder.take();
        }

        Result doVisit(rst::Lambda const& lambda) override
        {
            Builder builder(*this);

            utility::List<utility::Owned<Parameter>> parameters;
            for (auto const& parameter : lambda.parameters)
            {
                auto& parameter_type_tmp = builder.addTemporary(
                    "Lambda_ParameterType",
                    parameter->type->location
                );
                builder.addSegmented(*parameter->type, parameter_type_tmp);
                parameters.push_back(
                    utility::makeOwned<Parameter>(
                        parameter->identifier,
                        parameter_type_tmp,
                        parameter->location
                    )
                );
            }

            core::Location const return_type_location =
                lambda.return_type.hasValue() ? (*lambda.return_type)->location
                                              : lambda.location;

            auto& return_type_tmp =
                builder.addTemporary("Lambda_ReturnType", return_type_location);
            if (lambda.return_type.hasValue())
            {
                builder.addSegmented(**lambda.return_type, return_type_tmp);
            }
            else
            {
                // todo: as soon as we have custom types, we would need this access here to be in the global scope, e.g. a global:: prefix
                // todo: or as long as that is not done, just a new type of expression that contains an enum of important types
                builder.addAccess(
                    core::Identifier::make(core::UNIT_TYPE_NAME, core::Location::core()),
                    return_type_tmp,
                    lambda.location
                );
            }

            core::Identifier const name =
                lambda.name.hasValue() ? *lambda.name
                                       : core::Identifier::make(
                                             std::format("Lambda'{}", lambda_counter_++),
                                             lambda.location
                                         );

            utility::Owned<Flow> flow = apply(*lambda.body, true, "Function");

            builder.addStatement<FunctionConstructor>(
                name,
                std::move(parameters),
                return_type_tmp,
                std::move(flow),
                destination(),
                lambda.location
            );

            return builder.take();
        }

        Result doVisit(rst::UnitLiteral const& unit_literal) override
        {
            Builder builder(*this);

            builder.addStatement<Constant>(
                Unit::make(type_context_),
                destination(),
                unit_literal.location
            );

            return builder.take();
        }

        Result doVisit(rst::SizeLiteral const& size_literal) override
        {
            Builder builder(*this);

            builder.addStatement<Constant>(
                Size::make(size_literal.value, type_context_),
                destination(),
                size_literal.location
            );

            return builder.take();
        }

        Result doVisit(rst::FloatingPointLiteral const& floating_point_literal) override
        {
            Builder builder(*this);

            builder.addStatement<Constant>(
                Float::make(
                    floating_point_literal.value,
                    floating_point_literal.precision,
                    type_context_
                ),
                destination(),
                floating_point_literal.location
            );

            return builder.take();
        }

        Result doVisit(rst::StringLiteral const& string_literal) override
        {
            Builder builder(*this);

            builder.addStatement<Constant>(
                String::make(string_literal.value, type_context_),
                destination(),
                string_literal.location
            );

            return builder.take();
        }

        Result doVisit(rst::BoolLiteral const& bool_literal) override
        {
            Builder builder(*this);

            builder.addStatement<Constant>(
                Bool::make(bool_literal.value, type_context_),
                destination(),
                bool_literal.location
            );

            return builder.take();
        }

        Result doVisit(rst::Here const& here) override
        {
            Builder builder(*this);

            builder.addStatement<Constant>(
                Location::make(here.location, type_context_),
                destination(),
                here.location
            );

            return builder.take();
        }

        Result doVisit(rst::UnaryOperation const& unary_operation) override
        {
            Builder builder(*this);

            auto& operand_tmp = builder.addTemporary(
                "UnaryOperation_Operand",
                unary_operation.operand->location
            );
            builder.addSegmented(*unary_operation.operand, operand_tmp);

            auto& operand_dereferenced_tmp = builder.addTemporary(
                "UnaryOperation_Operand_Dereferenced",
                unary_operation.operand->location
            );
            builder.addStatement<Dereference>(
                operand_tmp,
                operand_dereferenced_tmp,
                unary_operation.operand->location
            );

            auto& operand_type_tmp = builder.addTemporary(
                "UnaryOperation_Operand_Type",
                unary_operation.location
            );
            {
                utility::List<std::reference_wrapper<Temporary const>> type_args;
                type_args.emplace_back(operand_dereferenced_tmp);
                builder.addStatement<TypeOf>(
                    std::move(type_args),
                    operand_type_tmp,
                    unary_operation.location
                );
            }

            auto& operator_function_identifier_tmp = builder.addTemporary(
                "UnaryOperation_OperatorFunctionIdentifier",
                unary_operation.location
            );
            builder.addStatement<GetUnaryOperatorFunctionIdentifier>(
                unary_operation.op,
                operand_type_tmp,
                operator_function_identifier_tmp,
                unary_operation.location
            );

            auto& operator_scope_tmp = builder.addTemporary(
                "UnaryOperation_OperatorScope",
                unary_operation.location
            );
            builder.addStatement<CurrentScope>(
                operator_scope_tmp,
                unary_operation.location
            );

            auto& operator_resolved_tmp = builder.addTemporary(
                "UnaryOperation_OperatorResolved",
                unary_operation.location
            );
            {
                utility::List<std::reference_wrapper<Temporary const>> resolve_args;
                resolve_args.emplace_back(operator_scope_tmp);
                resolve_args.emplace_back(operator_function_identifier_tmp);
                builder.addStatement<Intrinsic>(
                    core::Intrinsic::RESOLVE,
                    std::move(resolve_args),
                    operator_resolved_tmp,
                    unary_operation.location
                );
            }

            auto& operator_function_tmp = builder.addTemporary(
                "UnaryOperation_OperatorFunction",
                unary_operation.location
            );
            builder.addStatement<Access>(
                operator_resolved_tmp,
                operator_function_tmp,
                unary_operation.location
            );

            {
                utility::List<std::reference_wrapper<Temporary const>> call_args;
                call_args.emplace_back(operand_dereferenced_tmp);
                builder.addStatement<Call>(
                    operator_function_tmp,
                    std::move(call_args),
                    destination(),
                    unary_operation.location
                );
            }

            return builder.take();
        }

        Result doVisit(rst::BinaryOperation const& binary_operation) override
        {
            Builder builder(*this);

            auto& left_tmp = builder.addTemporary(
                "BinaryOperation_Left",
                binary_operation.left->location
            );
            builder.addSegmented(*binary_operation.left, left_tmp);

            auto& left_dereferenced_tmp = builder.addTemporary(
                "BinaryOperation_Left_Dereferenced",
                binary_operation.left->location
            );
            builder.addStatement<Dereference>(
                left_tmp,
                left_dereferenced_tmp,
                binary_operation.left->location
            );

            auto& right_tmp = builder.addTemporary(
                "BinaryOperation_Right",
                binary_operation.right->location
            );
            builder.addSegmented(*binary_operation.right, right_tmp);

            auto& right_dereferenced_tmp = builder.addTemporary(
                "BinaryOperation_Right_Dereferenced",
                binary_operation.right->location
            );
            builder.addStatement<Dereference>(
                right_tmp,
                right_dereferenced_tmp,
                binary_operation.right->location
            );

            auto& left_type_tmp = builder.addTemporary(
                "BinaryOperation_Left_Type",
                binary_operation.location
            );
            {
                utility::List<std::reference_wrapper<Temporary const>> type_args;
                type_args.emplace_back(left_dereferenced_tmp);
                builder.addStatement<TypeOf>(
                    std::move(type_args),
                    left_type_tmp,
                    binary_operation.location
                );
            }

            auto& right_type_tmp = builder.addTemporary(
                "BinaryOperation_Right_Type",
                binary_operation.location
            );
            {
                utility::List<std::reference_wrapper<Temporary const>> type_args;
                type_args.emplace_back(right_dereferenced_tmp);
                builder.addStatement<TypeOf>(
                    std::move(type_args),
                    right_type_tmp,
                    binary_operation.location
                );
            }

            auto& operator_function_identifier_tmp = builder.addTemporary(
                "BinaryOperation_OperatorFunctionIdentifier",
                binary_operation.location
            );
            builder.addStatement<GetBinaryOperatorFunctionIdentifier>(
                binary_operation.op,
                left_type_tmp,
                right_type_tmp,
                operator_function_identifier_tmp,
                binary_operation.location
            );

            auto& operator_scope_tmp = builder.addTemporary(
                "BinaryOperation_OperatorScope",
                binary_operation.location
            );
            builder.addStatement<CurrentScope>(
                operator_scope_tmp,
                binary_operation.location
            );

            auto& operator_resolved_tmp = builder.addTemporary(
                "BinaryOperation_OperatorResolved",
                binary_operation.location
            );
            {
                utility::List<std::reference_wrapper<Temporary const>> resolve_args;
                resolve_args.emplace_back(operator_scope_tmp);
                resolve_args.emplace_back(operator_function_identifier_tmp);
                builder.addStatement<Intrinsic>(
                    core::Intrinsic::RESOLVE,
                    std::move(resolve_args),
                    operator_resolved_tmp,
                    binary_operation.location
                );
            }

            auto& operator_function_tmp = builder.addTemporary(
                "BinaryOperation_OperatorFunction",
                binary_operation.location
            );
            builder.addStatement<Access>(
                operator_resolved_tmp,
                operator_function_tmp,
                binary_operation.location
            );

            {
                utility::List<std::reference_wrapper<Temporary const>> call_args;
                call_args.emplace_back(left_dereferenced_tmp);
                call_args.emplace_back(right_dereferenced_tmp);
                builder.addStatement<Call>(
                    operator_function_tmp,
                    std::move(call_args),
                    destination(),
                    binary_operation.location
                );
            }

            return builder.take();
        }

        Result doVisit(rst::TypeOf const& type_of) override
        {
            Builder builder(*this);

            utility::List<std::reference_wrapper<Temporary const>> arguments;
            for (auto const& expression : type_of.expressions)
            {
                auto& value_tmp =
                    builder.addTemporary("TypeOf_Value", expression->location);
                builder.addSegmented(*expression, value_tmp);
                arguments.emplace_back(value_tmp);
            }

            builder.addStatement<TypeOf>(
                std::move(arguments),
                destination(),
                type_of.location
            );

            return builder.take();
        }

        Result doVisit(rst::ArrayTypeConstructor const& array_type) override
        {
            Builder builder(*this);

            auto& element_type_tmp = builder.addTemporary(
                "ArrayType_ElementType",
                array_type.element_type->location
            );
            builder.addSegmented(*array_type.element_type, element_type_tmp);

            auto& length_tmp =
                builder.addTemporary("ArrayType_Length", array_type.length->location);
            builder.addSegmented(*array_type.length, length_tmp);

            builder.addStatement<ArrayTypeConstructor>(
                element_type_tmp,
                length_tmp,
                destination(),
                array_type.location
            );

            return builder.take();
        }

        Result doVisit(rst::ArrayConstructor const& array_constructor) override
        {
            Builder builder(*this);

            Temporary const* element_type_tmp = nullptr;
            if (array_constructor.element_type.hasValue())
            {
                element_type_tmp = &builder.addTemporary(
                    "ArrayConstructor_ElementType",
                    array_constructor.element_type.value()->location
                );
                builder.addSegmented(**array_constructor.element_type, *element_type_tmp);
            }

            utility::List<std::reference_wrapper<Temporary const>> elements;
            for (size_t const index :
                 std::views::iota(size_t {0}, array_constructor.elements.size()))
            {
                auto& element_tmp = builder.addTemporary(
                    std::format("ArrayConstructor_Element{}", index),
                    array_constructor.elements[index]->location
                );
                builder.addSegmented(*array_constructor.elements[index], element_tmp);
                elements.emplace_back(element_tmp);
            }

            builder.addStatement<ArrayConstructor>(
                element_type_tmp,
                std::move(elements),
                destination(),
                array_constructor.location
            );

            return builder.take();
        }

        void doVisit(rst::MatchCase const&) override
        {
            // Cases are also handled in the match visit method; therefore, this method is intentionally empty.
        }

        void doVisit(rst::Parameter const&) override
        {
            std::unreachable();
        }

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

    explicit Implementation(
        sources::SourceTree& source_tree,
        core::Reporter&      reporter,
        core::Context&       context,
        TypeContext&         type_context
    )
        : source_tree_(source_tree),
          reporter_(reporter),
          reducer_(source_tree, reporter, context),
          context_(context),
          type_context_(type_context)
    {}

    utility::Optional<utility::Owned<Flow>> segmentOrderedFile(
        std::filesystem::path const& file
    ) // todo: reduce duplication with below (templates)
    {
        reporter_.trace(diagnostics::SegmentOrderedFileEnter, core::Location::project())
            << "segment ordered file enter {file='" << file.string() << "'}";

        (void) source_tree_; // todo: use or remove

        utility::Optional<utility::Owned<rst::Statement>> reduced =
            reducer_.reduceOrderedFile(file);
        if (!reduced.hasValue())
        {
            reporter_.trace(
                diagnostics::SegmentOrderedFileExit,
                core::Location::project()
            ) << "segment ordered file exit {file='"
              << file.string() << "', status=no-reduce}";

            return std::nullopt;
        }

        utility::Owned<RET> ret =
            utility::makeOwned<RET>(reporter_, type_context_, lambda_counter_);

        utility::Owned<Flow> flow = ret->apply(**reduced, false, "Ordered");

        context_.print<Printer>(*flow, "bbt", file);
        context_.graph<Grapher>(*flow, "bbt", file);

        if (reporter_.isFailed())
        {
            reporter_.trace(
                diagnostics::SegmentOrderedFileExit,
                core::Location::project()
            ) << "segment ordered file exit {file='"
              << file.string() << "', status=fail}";

            return std::nullopt;
        }

        reporter_.trace(diagnostics::SegmentOrderedFileExit, core::Location::project())
            << "segment ordered file exit {file='" << file.string() << "', status=ok}";

        return flow;
    }

    utility::Optional<utility::Owned<Flows>> segmentUnorderedFile(
        std::filesystem::path const& file
    )
    {
        reporter_.trace(diagnostics::SegmentUnorderedFileEnter, core::Location::project())
            << "segment unordered file enter {file='" << file.string() << "'}";

        utility::Optional<utility::Owned<rst::File>> reduced =
            reducer_.reduceUnorderedFile(file);
        if (!reduced.hasValue())
        {
            reporter_.trace(
                diagnostics::SegmentUnorderedFileExit,
                core::Location::project()
            ) << "segment unordered file exit {file='"
              << file.string() << "', status=no-reduce}";

            return std::nullopt;
        }

        utility::Owned<RET> ret =
            utility::makeOwned<RET>(reporter_, type_context_, lambda_counter_);

        utility::Owned<Flows> flows = ret->apply(**reduced);

        context_.print<Printer>(*flows, "bbt", file);
        context_.graph<Grapher>(*flows, "bbt", file);

        if (reporter_.isFailed())
        {
            reporter_.trace(
                diagnostics::SegmentUnorderedFileExit,
                core::Location::project()
            ) << "segment unordered file exit {file='"
              << file.string() << "', status=fail}";

            return std::nullopt;
        }

        reporter_.trace(diagnostics::SegmentUnorderedFileExit, core::Location::project())
            << "segment unordered file exit {file='" << file.string() << "', status=ok}";

        return flows;
    }

    utility::Optional<utility::Owned<Flow>> segmentDeclaration(
        std::string const& code,
        std::string const& id
    )
    {
        reporter_.trace(diagnostics::SegmentDeclarationEnter, core::Location::project())
            << "segment declaration enter {id=" << id << "}";

        utility::Optional<utility::Owned<rst::Declaration>> reduced =
            reducer_.reduceDeclaration(code, id);
        if (!reduced.hasValue())
        {
            reporter_.trace(
                diagnostics::SegmentDeclarationExit,
                core::Location::project()
            ) << "segment declaration exit {id="
              << id << ", status=no-reduce}";

            return std::nullopt;
        }

        utility::Owned<RET> ret =
            utility::makeOwned<RET>(reporter_, type_context_, lambda_counter_);

        utility::Owned<Flow> flow = ret->apply(**reduced);

        std::filesystem::path path = std::filesystem::path("core") / id;
        context_.print<Printer>(*flow, "bbt", path);
        context_.graph<Grapher>(*flow, "bbt", path);

        if (reporter_.isFailed())
        {
            reporter_.trace(
                diagnostics::SegmentDeclarationExit,
                core::Location::project()
            ) << "segment declaration exit {id="
              << id << ", status=fail}";

            return std::nullopt;
        }

        reporter_.trace(diagnostics::SegmentDeclarationExit, core::Location::project())
            << "segment declaration exit {id=" << id << ", status=ok}";

        return flow;
    }

  private:
    sources::SourceTree& source_tree_;
    core::Reporter&      reporter_;
    rst::Reducer         reducer_;
    core::Context&       context_;
    TypeContext&         type_context_;

    size_t lambda_counter_ = 0;
};

ance::bbt::Segmenter::Segmenter(
    sources::SourceTree& source_tree,
    core::Reporter&      reporter,
    core::Context&       context,
    TypeContext&         type_context
)
    : implementation_(
          utility::makeOwned<Implementation>(source_tree, reporter, context, type_context)
      )
{}

ance::bbt::Segmenter::~Segmenter() = default;

ance::utility::Optional<ance::utility::Owned<ance::bbt::Flow>> ance::bbt::Segmenter::
    segmentOrderedFile(std::filesystem::path const& file)
{
    return implementation_->segmentOrderedFile(file);
}

ance::utility::Optional<ance::utility::Owned<ance::bbt::Flows>> ance::bbt::Segmenter::
    segmentUnorderedFile(std::filesystem::path const& file)
{
    return implementation_->segmentUnorderedFile(file);
}

ance::utility::Optional<ance::utility::Owned<ance::bbt::Flow>> ance::bbt::Segmenter::
    segmentDeclaration(std::string const& code, std::string const& id)
{
    return implementation_->segmentDeclaration(code, id);
}
