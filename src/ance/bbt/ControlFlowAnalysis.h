#ifndef ANCE_BBT_CONTROL_FLOW_ANALYSIS_H
#define ANCE_BBT_CONTROL_FLOW_ANALYSIS_H

#include "ance/utility/Containers.h"
#include "ance/utility/Owners.h"

#include "ance/core/Occurrence.h"

namespace ance::bbt
{
    template<typename Result>
    class DirectVisitor;

    struct BasicBlock;
    struct Flow;

    /// Analyzes occurrence counts across paths of a control flow using a visitor counter.
    core::Occurrence analyzeControlFlow(
        utility::List<utility::Owned<BasicBlock>> const& blocks,
        BasicBlock const&                                entry,
        DirectVisitor<size_t>&                           counter
    );

    /// Analyzes occurrence counts across paths of a control flow using a visitor counter.
    core::Occurrence analyzeControlFlow(Flow const& flow, DirectVisitor<size_t>& counter);

    /// Analyzes occurrence counts across paths of a control flow using a visitor counter.
    template<typename Counter = DirectVisitor<size_t>>
    core::Occurrence analyzeControlFlow(
        utility::List<utility::Owned<BasicBlock>> const& blocks,
        BasicBlock const&                                entry,
        Counter                                          counter = Counter {}
    )
    {
        DirectVisitor<size_t>& visitor = counter;
        return analyzeControlFlow(blocks, entry, visitor);
    }

    /// Analyzes occurrence counts across paths of a control flow using a visitor counter.
    template<typename Counter = DirectVisitor<size_t>>
    core::Occurrence analyzeControlFlow(Flow const& flow, Counter counter = Counter {})
    {
        DirectVisitor<size_t>& visitor = counter;
        return analyzeControlFlow(flow, visitor);
    }
}

#endif
