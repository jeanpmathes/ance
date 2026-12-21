#include "ance/rst/Reducer.Implementation.h"

#include "ance/core/Constants.h"

namespace ance::rst::reduction
{
    utility::Owned<Expression> AST::doVisit(ast::And const& and_expression)
    {
        EBuilder builder(*this, and_expression.location);

        // todo: assigners should be move assignments as soon as supported

        builder.pushAnonymousBindAndSetAsResult(
            utility::makeOwned<Access>(
                core::Identifier::make(core::BOOL_TYPE_NAME, core::Location::core()),
                and_expression.location
            ),
            core::VariabilityModifier::VARIABLE,
            core::Assigner::COPY_ASSIGNMENT,
            reduce(*and_expression.left)
        );

        builder.pushStatement(
            utility::makeOwned<If>(
                builder.createAccessToResult(),
                builder.createReductionAssignmentToResult(
                    core::Assigner::COPY_ASSIGNMENT,
                    *and_expression.right
                ),
                std::nullopt,
                and_expression.location
            )
        );

        utility::Owned<Expression> result = builder.take();

        if (and_expression.negated)
        {
            result = utility::makeOwned<UnaryOperation>(
                core::UnaryOperator::NOT,
                std::move(result),
                and_expression.location
            );
        }

        return result;
    }

    utility::Owned<Expression> AST::doVisit(ast::Or const& or_expression)
    {
        EBuilder builder(*this, or_expression.location);

        // todo: assigners should be move assignments as soon as supported

        builder.pushAnonymousBindAndSetAsResult(
            utility::makeOwned<Access>(
                core::Identifier::make(core::BOOL_TYPE_NAME, core::Location::core()),
                or_expression.location
            ),
            core::VariabilityModifier::VARIABLE,
            core::Assigner::COPY_ASSIGNMENT,
            reduce(*or_expression.left)
        );

        builder.pushStatement(
            utility::makeOwned<If>(
                utility::makeOwned<UnaryOperation>(
                    core::UnaryOperator::NOT,
                    builder.createAccessToResult(),
                    or_expression.location
                ),
                builder.createReductionAssignmentToResult(
                    core::Assigner::COPY_ASSIGNMENT,
                    *or_expression.right
                ),
                std::nullopt,
                or_expression.location
            )
        );

        utility::Owned<Expression> result = builder.take();

        if (or_expression.negated)
        {
            result = utility::makeOwned<UnaryOperation>(
                core::UnaryOperator::NOT,
                std::move(result),
                or_expression.location
            );
        }

        return result;
    }

    utility::Owned<Expression> AST::doVisit(ast::Lambda const& lambda)
    {
        SBuilder body_builder(*this);
        body_builder.pushReduction(*lambda.body);

        return createLambda(
            lambda.name,
            lambda.parameters,
            lambda.return_type,
            wrap(body_builder.take()),
            lambda.location
        );
    }

    utility::Owned<Expression> AST::doVisit(
        ast::ExpressionLambda const& expression_lambda
    )
    {
        utility::Owned<Statement> body = wrap(
            utility::makeOwned<Return>(
                reduce(*expression_lambda.body),
                expression_lambda.location
            )
        );

        return createLambda(
            expression_lambda.name,
            expression_lambda.parameters,
            expression_lambda.return_type,
            std::move(body),
            expression_lambda.location
        );
    }

    utility::Owned<Expression> AST::doVisit(ast::IfExpression const& if_expression)
    {
        EBuilder builder(*this, if_expression.location);

        utility::List<utility::Owned<Expression>> typeof_parameters;
        typeof_parameters.push_back(reduce(*if_expression.then_expression));
        typeof_parameters.push_back(reduce(*if_expression.else_expression));
        utility::Owned<Expression> common_type = utility::makeOwned<TypeOf>(
            std::move(typeof_parameters),
            if_expression.location
        );

        // todo: semantics are actually not correctly implemented because typeof currently evaluates the expressions
        builder.pushAnonymousBindAndSetAsResult(
            std::move(common_type),
            core::VariabilityModifier::VARIABLE,
            core::Assigner::COPY_ASSIGNMENT,
            std::nullopt
        );

        utility::Owned<Statement> then_part = builder.createReductionAssignmentToResult(
            core::Assigner::COPY_ASSIGNMENT,
            *if_expression.then_expression
        );
        utility::Optional else_part = builder.createReductionAssignmentToResult(
            core::Assigner::COPY_ASSIGNMENT,
            *if_expression.else_expression
        );

        builder.pushStatement(
            utility::makeOwned<If>(
                reduce(*if_expression.condition),
                std::move(then_part),
                std::move(else_part.value()),
                if_expression.location
            )
        );

        return builder.take();
    }

    utility::Owned<Expression> AST::doVisit(ast::MatchExpression const& match_expression)
    {
        EBuilder builder(*this, match_expression.location);

        utility::List<utility::Owned<Expression>> typeof_parameters;
        for (auto const& match_case : match_expression.cases)
        {
            typeof_parameters.push_back(reduce(*match_case->result));
        }
        utility::Owned<Expression> common_type = utility::makeOwned<TypeOf>(
            std::move(typeof_parameters),
            match_expression.location
        );

        // todo: semantics are actually not correctly implemented because typeof currently evaluates the expressions
        builder.pushAnonymousBindAndSetAsResult(
            std::move(common_type),
            core::VariabilityModifier::VARIABLE,
            core::Assigner::MOVE_ASSIGNMENT,
            std::nullopt
        );

        utility::List<utility::Owned<MatchCase>> cases;
        for (auto const& match_case : match_expression.cases)
        {
            utility::List<utility::Owned<Expression>> patterns;
            for (auto& pattern : match_case->patterns)
            {
                patterns.emplace_back(reduce(*pattern));
            }

            utility::Owned<Statement> body = builder.createReductionAssignmentToResult(
                core::Assigner::MOVE_ASSIGNMENT,
                *match_case->result
            );
            cases.emplace_back(
                utility::makeOwned<MatchCase>(
                    std::move(patterns),
                    match_case->default_pattern_location,
                    std::move(body),
                    match_case->location
                )
            );
        }

        builder.pushStatement(
            utility::makeOwned<Match>(
                reduce(*match_expression.value),
                std::move(cases),
                match_expression.location
            )
        );

        return builder.take();
    }
}
