#include "ance/bbt/Segmenter.Implementation.h"

#include <ranges>

#include "ance/bbt/Diagnostics.h"
#include "ance/bbt/Value.h"

#include "ance/bbt/intrinsics/Intrinsics.h"

namespace ance::bbt::segmentation
{
    Result RET::doVisit(rst::ErrorStatement const& error_statement)
    {
        Builder builder(*this);

        builder.addStatement<ErrorStatement>(error_statement.location);

        return builder.take();
    }

    Result RET::doVisit(rst::Block const& block)
    {
        return segmentInOrderedScope(block, [](Builder& builder, rst::Block const& node) {
            for (auto& statement : node.statements)
            {
                builder.addSegmented(*statement);
            }
        });
    }

    Result RET::doVisit(rst::Independent const& independent)
    {
        Builder builder(*this);

        auto& value_tmp = builder.addTemporary("Independent", independent.location);
        builder.addSegmented(*independent.expression, value_tmp);

        return builder.take();
    }

    Result RET::doVisit(rst::Assignment const& assignment)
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

    Result RET::doVisit(rst::If const& if_statement)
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

    Result RET::doVisit(rst::Loop const& loop)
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

    Result RET::doVisit(rst::Break const& break_statement)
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

    Result RET::doVisit(rst::Continue const& continue_statement)
    {
        if (state_.loops.empty())
        {
            reporter_.error(diagnostics::ContinueOutsideLoop, continue_statement.location)
                << "Continue statement outside of loop";

            return createEmptyResult();
        }

        Builder builder(*this);

        size_t const target_depth = state_.loops.back().scope_depth;
        for (OrderedScopeEnter const* const scope :
             state_.scopes | std::views::drop(target_depth) | std::views::reverse)
        {
            builder.addStatement<OrderedScopeExit>(*scope, continue_statement.location);
        }

        link(builder.getExit(), state_.loops.back().entry);

        builder.addDisconnectedBlock();

        return builder.take();
    }

    Result RET::doVisit(rst::Match const& match)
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

        builder.addSpecialBlock<SwitchBB>(value_tmp, std::move(cases), match.location);
        builder.addDisconnectedBlock(std::move(match_end));

        return builder.take();
    }

    Result RET::doVisit(rst::Return const& return_statement)
    {
        if (!state_.is_function)
        {
            reporter_.error(diagnostics::ReturnOutsideFunction, return_statement.location)
                << "Return statement outside of function";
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

        for (OrderedScopeEnter const* const scope : state_.scopes | std::views::reverse)
        {
            builder.addStatement<OrderedScopeExit>(*scope, return_statement.location);
        }

        builder.addSpecialBlock<ReturnBB>(return_statement.location);

        return builder.take();
    }

    Result RET::doVisit(rst::Bind const& bind)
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

        auto& is_variable_tmp = builder.addTemporary("Bind_IsVariable", bind.location);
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
                intrinsics::Declare::make(),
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

    Result RET::doVisit(rst::Erase const& erase)
    {
        Builder builder(*this);

        auto& identifier_tmp = builder.addTemporary("Erase_Identifier", erase.location);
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
                intrinsics::Erase::make(),
                std::move(args),
                discard_tmp,
                erase.location
            );
        }

        return builder.take();
    }

    Result RET::doVisit(rst::Assert const& assert)
    {
        Builder builder(*this);

        auto& condition_tmp =
            builder.addTemporary("Assert_Condition", assert.condition->location);
        builder.addSegmented(*assert.condition, condition_tmp);

        builder.addStatement<Assert>(condition_tmp, assert.condition->location);

        return builder.take();
    }
}
