#include "ance/cet/Runner.Implementation.h"

#include <ranges>
#include <stdexcept>
#include <utility>

#include "ance/cet/Diagnostics.h"

namespace ance::cet::execution
{
    void BBT::doVisit(bbt::ErrorLink const& error_link)
    {
        reporter_.error(diagnostics::CannotRunLink, error_link.location)
            << "Cannot execute this link";

        abort();
    }

    void BBT::doVisit([[maybe_unused]] bbt::Return const& return_link)
    {
        // todo: as soon as there is type inference, it would be nice if we get an error for wrong return types
        // todo: especially in obvious cases such as unit function but return 12;

        if (!state_.return_value.hasValue())
        {
            state_.return_value = bbt::Unit::make(type_context_);
        }

        state_.next = nullptr;
    }

    void BBT::doVisit(bbt::Branch const& branch_link)
    {
        utility::Shared<bbt::Value const> condition =
            deReference(scope().getTemporary(branch_link.condition).read());
        if (!expectType(
                *type_context_.Bool(),
                *condition->type(),
                branch_link.condition.location
            ))
        {
            abort();
            return;
        }

        if (deReference<bbt::Bool>(condition).value())
        {
            state_.next = &branch_link.true_branch;
        }
        else
        {
            state_.next = &branch_link.false_branch;
        }
    }

    void BBT::doVisit(bbt::Jump const& jump_link)
    {
        state_.next = &jump_link.target;
    }

    void BBT::doVisit(bbt::Switch const& switch_link)
    {
        utility::Shared<bbt::Value const> condition =
            scope().getTemporary(switch_link.condition).read();
        utility::Shared<bbt::Type const> condition_type = condition->type();

        utility::List<utility::Shared<bbt::Value const>> case_patterns = {};
        utility::Optional<core::Location>                default_pattern_location;
        bool                                             has_invalid_case = false;
        for (auto const& current_case : switch_link.cases)
        {
            if (current_case->pattern == nullptr)
            {
                default_pattern_location = current_case->pattern_location;
                break;
            }

            utility::Shared<bbt::Value const> value =
                deReference(scope().getTemporary(*current_case->pattern).read());
            if (!expectType(
                    *condition_type,
                    *value->type(),
                    current_case->pattern->location
                ))
            {
                has_invalid_case = true;
                continue;
            }

            case_patterns.emplace_back(std::move(value));
        }

        if (has_invalid_case)
        {
            abort();
            return;
        }

        if (!default_pattern_location.hasValue())
        {
            // todo: should actually depend on the number of states of type, e.g. for bool two patterns with no default would be fine
            // todo: that should also bring back the countability and abstract and all the other extra checks of old match, but better

            reporter_.error(diagnostics::IncompleteMatch, switch_link.location)
                << "Match does not cover all possible states of type "
                << condition_type->annotated();

            abort();
            return;
        }

        if (case_patterns.size() + 1 < switch_link.cases.size())
        {
            for (auto const& unreachable_case :
                 switch_link.cases | std::views::drop(case_patterns.size() + 1))
            {
                reporter_.warning(
                    diagnostics::UnreachablePattern,
                    unreachable_case->pattern_location
                ) << "Unreachable pattern"
                  << core::Reporter::Label() << "this pattern is already covered"
                  << core::Reporter::Annotation(default_pattern_location.value())
                  << "Covered by preceding default pattern";
            }
        }

        for (size_t const index : std::views::iota(size_t {0}, case_patterns.size()))
        {
            utility::Shared<bbt::Value const> current_pattern = case_patterns[index];

            for (size_t const other_index : std::views::iota(size_t {0}, index))
            {
                utility::Shared<bbt::Value const> other_pattern =
                    case_patterns[other_index];

                if (other_pattern->equals(*current_pattern))
                {
                    reporter_.warning(
                        diagnostics::UnreachablePattern,
                        switch_link.cases[index]->pattern_location
                    ) << "Unreachable pattern"
                      << core::Reporter::Label() << "this pattern is already covered"
                      << core::Reporter::Annotation(
                             switch_link.cases[other_index]->pattern_location
                         )
                      << "Covered by preceding pattern";

                    break;
                }
            }
        }

        bbt::BasicBlock const* next = nullptr;

        for (size_t const index : std::views::iota(size_t {0}, switch_link.cases.size()))
        {
            bool const is_default_case = switch_link.cases[index]->pattern == nullptr;

            if (is_default_case || case_patterns[index]->equals(*condition))
            {
                next = &switch_link.cases[index]->target;

                break;
            }
        }

        if (next == nullptr)
        {
            throw std::logic_error("Failed to match any case of validated switch");
        }

        state_.next = next;
    }
}
