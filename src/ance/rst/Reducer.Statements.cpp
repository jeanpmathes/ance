#include "ance/rst/Reducer.Implementation.h"

#include "ance/rst/Diagnostics.h"

namespace ance::rst::reduction
{
    utility::Owned<Statement> AST::doVisit(ast::If const& if_statement)
    {
        utility::Owned<Expression> condition = reduce(*if_statement.condition);

        utility::Owned<Statement> true_part = wrap(reduce(*if_statement.true_part));

        utility::Optional<utility::Owned<Statement>> false_part;
        if (if_statement.false_part.hasValue())
        {
            false_part = wrap(reduce(**if_statement.false_part));
        }

        return utility::makeOwned<If>(
            std::move(condition),
            std::move(true_part),
            std::move(false_part),
            if_statement.location
        );
    }

    utility::Owned<Statement> AST::doVisit(ast::Loop const& loop)
    {
        return utility::makeOwned<Loop>(wrap(reduce(*loop.body)), loop.location);
    }

    utility::Owned<Statement> AST::doVisit(ast::Return const& return_statement)
    {
        utility::Owned<Statement> reduced = RstConverter::doVisit(return_statement);

        if (return_statement.value.hasValue())
        {
            if (dynamic_cast<ast::UnitLiteral const*>(return_statement.value->get()))
            {
                // todo: this dynamic cast is kinda ugly
                // todo: ideally, there would be an analysis layer after each phase
                // todo: and one could then define patterns to look for so each inspection does not need a complete new visitor

                reporter_.warning(
                    diagnostics::RedundantUnitReturn,
                    return_statement.value.value()->location
                ) << "Explicit unit literal in return statement"
                  << core::Reporter::Label() << "omit this unit literal";
            }
        }

        return reduced;
    }

    utility::Owned<Statement> AST::doVisit(ast::While const& while_statement)
    {
        SBuilder builder(*this);

        utility::Owned<Expression> condition = reduce(*while_statement.condition);

        builder.pushStatement(
            utility::makeOwned<If>(
                utility::makeOwned<UnaryOperation>(
                    core::UnaryOperator::NOT,
                    std::move(condition),
                    while_statement.condition->location
                ),
                utility::makeOwned<Break>(while_statement.location),
                std::nullopt,
                while_statement.location
            )
        );

        builder.pushReduction(*while_statement.body);

        return utility::makeOwned<Loop>(wrap(builder.take()), while_statement.location);
    }
}
