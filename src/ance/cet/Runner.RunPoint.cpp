#include "ance/cet/Runner.Implementation.h"

namespace ance::cet::execution
{
    RunPoint::RunPoint(
        utility::Shared<bbt::Flow const>                           executed_flow,
        utility::Optional<utility::Shared<bbt::Type const>> const& type,
        Scope*                                                     initial_scope
    )
        : flow(std::move(executed_flow)),
          return_type(type),
          block(&flow->entry),
          scope(initial_scope)
    {}

    RunPoint& RunPoint::getExecutableRunPoint()
    {
        if (stack().empty())
        {
            return *this;
        }

        return stack().back();
    }

    RunPoint const& RunPoint::getExecutableRunPoint() const
    {
        if (stack().empty())
        {
            return *this;
        }

        return stack().back();
    }

    bool RunPoint::isTopLevel() const
    {
        return stack().empty();
    }

    bool RunPoint::isExecuting() const
    {
        return getExecutableRunPoint().executing_;
    }

    void RunPoint::enter()
    {
        executing_ = true;
        blocker_   = std::nullopt;
    }

    void RunPoint::exit()
    {
        executing_ = false;
    }

    void RunPoint::popLevel(utility::Shared<bbt::Value const> lower_return_value)
    {
        stack().pop_back();

        auto next = this;

        if (!stack().empty())
        {
            next = &stack().back();
        }

        next->return_value = lower_return_value;
    }

    void RunPoint::pushLevel(
        utility::Shared<bbt::Flow const>                           executed_flow,
        utility::Optional<utility::Shared<bbt::Type const>> const& expected_return_type,
        Scope&                                                     initial_scope
    ) const
    {
        RunPoint& lower_level = stack().emplace_back(
            std::move(executed_flow),
            expected_return_type,
            &initial_scope
        );
        lower_level.target_stack_ = target_stack_;
    }

    utility::Optional<PendingResolution> const& RunPoint::getBlocker() const
    {
        return getExecutableRunPoint().blocker_;
    }

    void RunPoint::setBlocker(PendingResolution const& blocker)
    {
        blocker_ = blocker;
    }

    std::list<RunPoint>& RunPoint::stack() const
    {
        return *target_stack_;
    }
}
