#include "ance/cet/Runner.Implementation.h"

#include <string>
#include <utility>

#include "ance/cet/Diagnostics.h"

namespace ance::cet::execution
{
    std::ostream& operator<<(std::ostream& os, ExecutionResult const result)
    {
        switch (result)
        {
            case ExecutionResult::Completed:
                os << "Completed";
                break;
            case ExecutionResult::Pending:
                os << "Pending";
                break;
            case ExecutionResult::Yield:
                os << "Yield";
                break;
            case ExecutionResult::Error:
                os << "Error";
                break;
        }

        return os;
    }

    State::State(
        Scope*                 scope,
        RunPoint*              run_point,
        size_t const           statement_index,
        bbt::BasicBlock const* next_block
    )
        : current_run_point(run_point),
          current_statement_index(statement_index),
          current_scope(scope),
          next(next_block)
    {}

    void BBT::schedule(
        utility::Shared<bbt::Flow const>                           flow,
        utility::Optional<utility::Shared<bbt::Type const>> const& expected_return_type,
        Scope*                                                     scope
    )
    {
        reporter_.trace(diagnostics::RunnerScheduleFlow, core::Location::nowhere())
            << "schedule flow {id=" << flow->id() << "}";

        scheduled_flows_.emplace_back(flow);

        scope = scope != nullptr ? scope : &project_scope_;
        run_points_.emplace_back(std::move(flow), expected_return_type, scope);
    }

    void BBT::scheduleCore(utility::Owned<bbt::Flow> flow)
    {
        schedule(
            utility::Shared<bbt::Flow const>(
                *utility::Owned<bbt::Flow>::release(std::move(flow))
            ),
            std::nullopt,
            core_language_scope_.get()
        );
    }

    bool BBT::hasExecutableRunPoints() const
    {
        return std::ranges::any_of(run_points_, [](RunPoint const& run_point) {
            return !run_point.isExecuting();
        });
    }

    std::list<RunPoint>::iterator BBT::getRunPointBegin()
    {
        return run_points_.begin();
    }

    std::list<RunPoint>::iterator BBT::getRunPointEnd()
    {
        return run_points_.end();
    }

    std::list<RunPoint>::iterator BBT::removeRunPoint(
        std::list<RunPoint>::iterator const& index
    )
    {
        return run_points_.erase(index);
    }

    void BBT::scheduleFlows(utility::Shared<bbt::Flows const> const& flows)
    {
        for (auto const& flow : flows->flows)
        {
            schedule(
                utility::Shared<bbt::Flow const>::alias(flows, *flow),
                std::nullopt,
                &project_scope_
            );
        }
    }

    void BBT::reportBlockers() const
    {
        for (auto const& run_point : run_points_)
        {
            auto const& blocker = run_point.getBlocker();

            if (blocker.hasValue())
            {
                auto const& [identifier, reason] = blocker.value();

                auto message =
                    reporter_.error(diagnostics::UnresolvedName, identifier.location());

                message << "Use of undefined and unresolvable name " << identifier;

                if (std::holds_alternative<FindResult::Erased>(reason))
                {
                    auto const& [erase_location, declaration_location, hides_outer_declaration] =
                        std::get<FindResult::Erased>(reason);

                    if (hides_outer_declaration)
                    {
                        message << core::Reporter::Annotation(declaration_location)
                                << "Declaration blocks access to " << identifier
                                << " in outer scopes, even after erase";
                    }

                    message << core::Reporter::Annotation(erase_location) << identifier
                            << " was erased here";
                }
            }
        }
    }

    std::tuple<ExecutionResult, utility::Shared<bbt::Value const>> BBT::execute(
        RunPoint* run_point
    )
    {
        State previous_state = std::move(state_);
        state_               = State(
            run_point->scope,
            run_point,
            run_point->statement_index,
            run_point->block
        );

        run_point->enter();

        reporter_.trace(diagnostics::RunnerRunPointEnter, core::Location::nowhere())
            << "execute run point enter {block="
            << (state_.next != nullptr ? std::to_string(state_.next->id) : "null")
            << ", statement_index=" << state_.current_statement_index << "}";

        while (!state_.execution_result.hasValue() && state_.next != nullptr)
        {
            run_point->block = state_.next;
            visit(*state_.next);
        }

        run_point->exit();

        run_point->scope           = state_.current_scope;
        run_point->block           = state_.next;
        run_point->statement_index = state_.current_statement_index;

        ExecutionResult const result =
            state_.execution_result.valueOr(ExecutionResult::Completed);
        utility::Shared<bbt::Value const> return_value =
            state_.return_value.valueOr(bbt::Unit::make(type_context_));

        reporter_.trace(diagnostics::RunnerRunPointExit, core::Location::nowhere())
            << "execute run point exit {result=" << result
            << ", return_value=" << return_value->toString()
            << ", return_type=" << return_value->type()->name() << "}";

        state_ = std::move(previous_state);

        return {result, return_value};
    }

    ExecutionResult BBT::execute(RunPoint& run_point)
    {
        auto [result, return_value] = execute(&run_point.getExecutableRunPoint());

        if (!run_point.isTopLevel() && result == ExecutionResult::Completed)
        {
            result = ExecutionResult::Yield;
            run_point.popLevel(return_value);
        }

        return result;
    }

    void BBT::abort()
    {
        reporter_.trace(diagnostics::RunnerAbort, core::Location::nowhere())
            << "abort execution";

        state_.execution_result = ExecutionResult::Error;
    }

    void BBT::block(PendingResolution const& blocker)
    {
        reporter_.trace(diagnostics::RunnerBlock, core::Location::nowhere())
            << "block execution pending on " << blocker.identifier;

        state_.execution_result = ExecutionResult::Pending;

        state_.current_run_point->setBlocker(blocker);
    }

    void BBT::yield()
    {
        reporter_.trace(diagnostics::RunnerYield, core::Location::nowhere()) << "yield";

        state_.execution_result = ExecutionResult::Yield;
    }
}
