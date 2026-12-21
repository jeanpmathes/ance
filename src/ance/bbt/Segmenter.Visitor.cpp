#include "Segmenter.Implementation.h"

#include <format>
#include <ranges>
#include <stack>

#include "ControlFlowAnalysis.h" // todo: set more strict include conventions
#include "Diagnostics.h"

namespace ance::bbt::segmentation
{
    RET::RET(core::Reporter& reporter, TypeContext& type_context, size_t& lambda_counter)
        : reporter_(reporter),
          type_context_(type_context),
          lambda_counter_(lambda_counter)
    {}

    RET::BlockOutput RET::block(BaseBB const& base_bb)
    {
        return {
            .created  = base_bb.isCreated(),
            .index    = base_bb.isCreated() ? base_bb.index() : 0,
            .has_code = base_bb.hasCode()
        };
    }

    utility::Owned<Flows> RET::apply(rst::File const& file)
    {
        utility::List<utility::Owned<Flow>> flows;

        for (auto const& declaration : file.declarations)
        {
            flows.emplace_back(apply(*declaration));
        }

        return utility::makeOwned<Flows>(std::move(flows), file.location);
    }

    utility::Owned<Flow> RET::apply(rst::Declaration const& declaration)
    {
        return apply(declaration, false, declaration.displayName());
    }

    template<typename Segmentable>
    utility::Owned<Flow> RET::apply(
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

            reporter_.trace(diagnostics::SegmentCreateBlock, core::Location::nowhere())
                << "apply create block " << block(current);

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

    template utility::Owned<Flow> RET::apply<rst::Declaration>(
        rst::Declaration const&,
        bool,
        std::string
    );

    template utility::Owned<Flow> RET::apply<rst::Statement>(
        rst::Statement const&,
        bool,
        std::string
    );

    std::reference_wrapper<BaseBB> RET::simplify(std::reference_wrapper<BaseBB> entry)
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
            reporter_.warning(diagnostics::UnreachableCode, first_unreachable_location)
                << "Unreachable code" << core::Reporter::Label()
                << "this code cannot be reached";
        }

        reporter_.trace(diagnostics::SegmentSimplifyExit, core::Location::nowhere())
            << "simplify exit {entry=" << block(current_entry)
            << ", count(reachable_blocks)=" << simplified.size() << "}";

        return current_entry;
    }

    void RET::link(
        std::reference_wrapper<SimpleBB> const from,
        std::reference_wrapper<BaseBB> const   to
    )
    {
        assert(&from.get() != &to.get());

        from.get().link(to.get());
    }

    Segment RET::segment(rst::Declaration const& declaration)
    {
        Result result = visit(declaration);
        storeBlocks(std::move(result.blocks));
        return result.segment;
    }

    Segment RET::segment(rst::Statement const& statement)
    {
        Result result = visit(statement);
        storeBlocks(std::move(result.blocks));
        return result.segment;
    }

    Segment RET::segment(
        utility::Optional<utility::Owned<rst::Statement>> const& statement
    )
    {
        if (statement.hasValue()) return segment(**statement);

        Result result = createEmptyResult();
        storeBlocks(std::move(result.blocks));
        return result.segment;
    }

    Segment RET::segment(rst::Expression const& expression, Temporary const& destination)
    {
        Temporary const* const previous_destination = current_destination_;
        current_destination_                        = &destination;

        Result result = visit(expression);
        storeBlocks(std::move(result.blocks));

        current_destination_ = previous_destination;
        return result.segment;
    }

    Temporary const& RET::destination() const
    {
        assert(current_destination_ != nullptr);
        return *current_destination_;
    }

    void RET::storeBlocks(utility::List<utility::Owned<BaseBB>>&& blocks)
    {
        state_.bbs.insert(
            state_.bbs.end(),
            std::make_move_iterator(blocks.begin()),
            std::make_move_iterator(blocks.end())
        );
    }

    void RET::storeBlocks(Result&& result)
    {
        storeBlocks(std::move(result.blocks));
    }

    Result RET::createEmptyResult()
    {
        Builder builder(*this);
        return builder.take();
    }

    template<typename NodeType>
    void RET::traceVisit(
        core::DiagnosticDefinition const& definition,
        std::string_view const            kind,
        NodeType const&                   node
    )
    {
        if (!reporter_.isTraceEnabled()) return;

        reporter_.trace(definition, node.location)
            << "visit " << kind << " " << summarize(node);
    }

    void RET::preVisit(rst::Declaration const& declaration)
    {
        traceVisit(diagnostics::SegmentVisitDeclaration, "declaration", declaration);
    }

    void RET::preVisit(rst::Statement const& statement)
    {
        traceVisit(diagnostics::SegmentVisitStatement, "statement", statement);
    }

    void RET::preVisit(rst::Expression const& expression)
    {
        traceVisit(diagnostics::SegmentVisitExpression, "expression", expression);
    }

    void RET::doVisit(rst::File const&)
    {
        // See the respective apply method.
    }

    void RET::doVisit(rst::MatchCase const&)
    {
        // Cases are also handled in the match visit method; therefore, this method is intentionally empty.
    }

    void RET::doVisit(rst::Parameter const&)
    {
        std::unreachable();
    }
}
