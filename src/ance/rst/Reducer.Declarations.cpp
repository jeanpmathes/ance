#include "ance/rst/Reducer.Implementation.h"

#include "ance/core/Constants.h"

namespace ance::rst::reduction
{
    utility::Owned<Declaration> AST::doVisit(ast::ErrorDeclaration const& error)
    {
        return utility::makeOwned<RunnableDeclaration>(
            utility::makeOwned<ErrorStatement>(error.location),
            error.location
        );
    }

    utility::Owned<Declaration> AST::doVisit(ast::RunnableDeclaration const& runnable)
    {
        return utility::makeOwned<RunnableDeclaration>(
            wrap(reduce(*runnable.body)),
            runnable.location
        );
    }

    utility::Owned<Declaration> AST::doVisit(
        ast::FunctionDeclaration const& function_declaration
    )
    {
        // todo: as soon as we have custom types, we would need this access here to be in the global scope, e.g. a global:: prefix
        // todo: or as long as that is not done, just a new type of expression that contains an enum of important types
        // todo: remove that constants file to find all places
        utility::Owned<Expression> function_type = utility::makeOwned<Access>(
            core::Identifier::make(core::FUNCTION_TYPE_NAME, core::Location::core()),
            function_declaration.location
        );

        SBuilder body_builder(*this);
        body_builder.pushReduction(*function_declaration.body);

        utility::Owned<Expression> function_value = createLambda(
            function_declaration.identifier,
            function_declaration.parameters,
            function_declaration.return_type,
            wrap(body_builder.take()),
            function_declaration.location
        );

        return utility::makeOwned<NameDeclaration>(
            function_declaration.access_modifier,
            function_declaration.execution_modifier,
            function_declaration.identifier,
            std::move(function_type),
            core::Assigner::COPY_ASSIGNMENT, // todo: should be move
            std::move(function_value),
            function_declaration.location
        );
    }
}
