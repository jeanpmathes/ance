#include "ance/bbt/Segmenter.Implementation.h"

#include <algorithm>

namespace ance::bbt::segmentation
{
    void BaseBB::enter(BaseBB& incoming)
    {
        incoming_.insert(&incoming);
    }

    void BaseBB::push(utility::Owned<Statement> statement)
    {
        statements_.emplace_back(std::move(statement));
    }

    utility::Owned<BasicBlock> BaseBB::createBlock(size_t id)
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

    bool BaseBB::isCreated() const
    {
        return id_ != 0;
    }

    size_t BaseBB::index() const
    {
        return id_ - 1;
    }

    bool BaseBB::hasCode() const
    {
        return !statements_.empty();
    }

    bool BaseBB::isRelevantForReachability() const
    {
        return std::ranges::any_of(statements_, [](auto const& statement) {
            return statement->isRelevantForReachability();
        });
    }

    core::Location BaseBB::location() const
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

    std::tuple<BaseBB*, std::unordered_set<BaseBB*>> BaseBB::simplify()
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

    void BaseBB::prune()
    {
        if (statements_.empty() && incoming_.empty())
        {
            for (auto& successor : successors())
            {
                successor->incoming_.erase(this);
            }
        }
    }

    SimpleBB::SimpleBB(utility::Owned<Statement> statement)
    {
        push(std::move(statement));
    }

    void SimpleBB::link(BaseBB& successor)
    {
        assert(successor_ == nullptr);
        successor_ = &successor;

        successor.enter(*this);
    }

    utility::Owned<Link> SimpleBB::createLink(
        std::span<utility::Owned<BasicBlock> const> const blocks
    )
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

    std::unordered_set<BaseBB*> SimpleBB::successors() const
    {
        std::unordered_set<BaseBB*> links;

        if (successor_ != nullptr) links.emplace(successor_);

        return links;
    }

    void SimpleBB::swap(
        std::reference_wrapper<BaseBB> const original,
        std::reference_wrapper<BaseBB> const replacement
    )
    {
        if (successor_ == &original.get())
        {
            successor_ = &replacement.get();
        }
    }

    BranchBB::BranchBB(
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

    utility::Owned<Link> BranchBB::createLink(
        std::span<utility::Owned<BasicBlock> const> blocks
    )
    {
        return utility::makeOwned<Branch>(
            condition_,
            *blocks[true_.get().index()],
            *blocks[false_.get().index()],
            source_location_
        );
    }

    std::unordered_set<BaseBB*> BranchBB::successors() const
    {
        std::unordered_set<BaseBB*> links;

        links.emplace(&true_.get());
        links.emplace(&false_.get());

        return links;
    }

    void BranchBB::swap(
        std::reference_wrapper<BaseBB> const original,
        std::reference_wrapper<BaseBB> const replacement
    )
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

    SwitchBB::SwitchBB(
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

    utility::Owned<Link> SwitchBB::createLink(
        std::span<utility::Owned<BasicBlock> const> blocks
    )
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

    std::unordered_set<BaseBB*> SwitchBB::successors() const
    {
        std::unordered_set<BaseBB*> links;

        for (auto& [pattern, pattern_location, block, location] : cases_)
        {
            links.emplace(&block.get());
        }

        return links;
    }

    void SwitchBB::swap(
        std::reference_wrapper<BaseBB> const original,
        std::reference_wrapper<BaseBB> const replacement
    )
    {
        for (auto& current_case : cases_)
        {
            if (&current_case.block.get() == &original.get())
            {
                current_case.block = replacement;
            }
        }
    }

    ReturnBB::ReturnBB(core::Location const& source_location)
        : source_location_(source_location)
    {}

    utility::Owned<Link> ReturnBB::createLink(std::span<utility::Owned<BasicBlock> const>)
    {
        return utility::makeOwned<Return>(core::Location::project());
    }

    std::unordered_set<BaseBB*> ReturnBB::successors() const
    {
        return {};
    }

    void ReturnBB::swap(
        std::reference_wrapper<BaseBB> const,
        std::reference_wrapper<BaseBB> const
    )
    {
        // Nothing to do.
    }
}
