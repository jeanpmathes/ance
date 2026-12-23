#include "ance/bbt/Segmenter.Implementation.h"

#include <format>

#include "ance/bbt/Value.h"

#include "ance/bbt/intrinsics/Intrinsics.h"

namespace ance::bbt::segmentation
{
    RET::Builder::Builder(RET& ret) : ret_(ret)
    {
        utility::Owned<SimpleBB> block = utility::makeOwned<SimpleBB>();

        entry_ = std::ref(*block);
        exit_  = entry_;

        blocks_.emplace_back(std::move(block));
    }

    Temporary& RET::Builder::addTemporary(std::string id, core::Location const& location)
    {
        size_t&     counter      = ret_.state_.temporary_name_counters[id];
        std::string temporary_id = std::format("{}'{}", id, counter++);

        return addStatement<Temporary>(std::move(temporary_id), location);
    }

    void RET::Builder::addAccess(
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
                intrinsics::Resolve::make(),
                std::move(args),
                resolved_tmp,
                location
            );
        }

        addStatement<Access>(resolved_tmp, target, location);
    }

    void RET::Builder::addSegmented(rst::Statement const& statement)
    {
        auto [result_entry, result_exit] = ret_.segment(statement);

        link(exit_.value(), result_entry);
        exit_ = result_exit;
    }

    void RET::Builder::addSegmented(
        rst::Expression const& expression,
        Temporary const&       destination
    )
    {
        auto [result_entry, result_exit] = ret_.segment(expression, destination);

        link(exit_.value(), result_entry);
        exit_ = result_exit;
    }

    void RET::Builder::addDisconnectedBlock()
    {
        addDisconnectedBlock(utility::makeOwned<SimpleBB>());
    }

    void RET::Builder::addDisconnectedBlock(utility::Owned<SimpleBB> block)
    {
        std::reference_wrapper block_ref = *block;

        blocks_.emplace_back(std::move(block));
        exit_ = block_ref;
    }

    std::reference_wrapper<SimpleBB> RET::Builder::getEntry() const
    {
        assert(entry_.hasValue());
        return entry_.value();
    }

    std::reference_wrapper<SimpleBB> RET::Builder::getExit() const
    {
        assert(exit_.hasValue());
        return exit_.value();
    }

    Result RET::Builder::take()
    {
        assert(entry_.hasValue());
        assert(exit_.hasValue());

        return Result {
            .blocks  = std::move(blocks_),
            .segment = {.entry = entry_.value(), .exit = exit_.value()}
        };
    }
}
