#include "ance/rst/Reducer.Implementation.h"

namespace ance::rst::reduction
{
    AST::SBuilder::SBuilder(AST& ast) : ast_(ast) {}

    void AST::SBuilder::pushReduction(ast::Statement const& statement)
    {
        pushStatement(ast_.reduce(statement));
    }

    void AST::SBuilder::pushStatement(utility::Owned<Statement> statement)
    {
        statements_.emplace_back(std::move(statement));
    }

    Statements&& AST::SBuilder::take()
    {
        return std::move(statements_);
    }

    AST::EBuilder::EBuilder(AST& ast, core::Location const& location)
        : ast_(ast),
          location_(location)
    {}

    core::Identifier AST::EBuilder::pushAnonymousBind(
        utility::Owned<Expression>                    type,
        core::VariabilityModifier const               variability,
        core::Assigner const                          assigner,
        utility::Optional<utility::Owned<Expression>> definition
    )
    {
        core::Identifier const identifier = ast_.getAnonymousIdentifier(location_);

        statements_.emplace_back(
            utility::makeOwned<Bind>(
                identifier,
                variability,
                std::move(type),
                assigner,
                std::move(definition),
                location_
            )
        );

        return identifier;
    }

    void AST::EBuilder::pushAnonymousBindAndSetAsResult(
        utility::Owned<Expression>                    type,
        core::VariabilityModifier const               variability,
        core::Assigner const                          assigner,
        utility::Optional<utility::Owned<Expression>> definition
    )
    {
        core::Identifier const identifier = pushAnonymousBind(
            std::move(type),
            variability,
            assigner,
            std::move(definition)
        );

        result_ = identifier;
    }

    utility::Owned<Expression> AST::EBuilder::createAccess(
        core::Identifier const& identifier
    )
    {
        return utility::makeOwned<Access>(identifier, location_);
    }

    utility::Owned<Expression> AST::EBuilder::createAccessToResult()
    {
        assert(result_.hasValue());

        return createAccess(result_.value());
    }

    utility::Owned<Statement> AST::EBuilder::createAssignment(
        core::Identifier const&    identifier,
        core::Assigner const       assigner,
        utility::Owned<Expression> value
    )
    {
        return utility::makeOwned<Assignment>(
            createAccess(identifier),
            assigner,
            std::move(value),
            location_
        );
    }

    utility::Owned<Statement> AST::EBuilder::createAssignmentToResult(
        core::Assigner const       assigner,
        utility::Owned<Expression> value
    )
    {
        assert(result_.hasValue());
        return createAssignment(result_.value(), assigner, std::move(value));
    }

    utility::Owned<Statement> AST::EBuilder::createReductionAssignmentToResult(
        core::Assigner const   assigner,
        ast::Expression const& expression
    )
    {
        assert(result_.hasValue());
        return createAssignmentToResult(assigner, ast_.reduce(expression));
    }

    void AST::EBuilder::pushStatement(utility::Owned<Statement> statement)
    {
        statements_.emplace_back(std::move(statement));
    }

    utility::Owned<Expression> AST::EBuilder::take()
    {
        return utility::makeOwned<BlockExpression>(
            std::move(statements_),
            createAccessToResult(),
            location_
        );
    }
}
