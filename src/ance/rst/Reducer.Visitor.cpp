#include "ance/rst/Reducer.Implementation.h"

#include <format>
#include <string>

#include "ance/rst/Diagnostics.h"
#include "ance/rst/Printer.h"

namespace ance::rst::reduction
{
    Statements toStatements(utility::Owned<Statement> statement)
    {
        Statements statements;
        statements.emplace_back(std::move(statement));
        return statements;
    }

    AST::AST(core::Reporter& reporter) : reporter_(reporter) {}

    utility::Owned<File> AST::reduce(ast::File const& file)
    {
        return visit(file);
    }

    utility::Owned<Declaration> AST::reduce(ast::Declaration const& declaration)
    {
        return visit(declaration);
    }

    utility::Owned<Statement> AST::reduce(ast::Statement const& statement)
    {
        (void) reporter_; //todo: use reporter or remove from reducer at some point

        return visit(statement);
    }

    utility::Owned<Expression> AST::reduce(ast::Expression const& expression)
    {
        return visit(expression);
    }

    utility::Owned<Parameter> AST::reduce(ast::Parameter const& parameter)
    {
        return visit(parameter);
    }

    utility::Owned<Expression> AST::createLambda(
        utility::Optional<core::Identifier> const&                name,
        utility::List<utility::Owned<ast::Parameter>> const&      ast_parameters,
        utility::Optional<utility::Owned<ast::Expression>> const& ast_return_type,
        utility::Owned<Statement>                                 body,
        core::Location const&                                     location
    )
    {
        utility::List<utility::Owned<Parameter>> parameters;
        for (auto const& parameter : ast_parameters)
        {
            parameters.push_back(reduce(*parameter));
        }

        utility::Optional<utility::Owned<Expression>> return_type;
        if (ast_return_type.hasValue())
        {
            return_type = reduce(**ast_return_type);
        }

        return utility::makeOwned<Lambda>(
            name,
            std::move(parameters),
            std::move(return_type),
            std::move(body),
            location
        );
    }

    core::Identifier AST::getAnonymousIdentifier(core::Location const& location)
    {
        std::string const id =
            std::format("anonymous<{}>", anonymous_variable_counter_++);
        core::Identifier const identifier = core::Identifier::make(id, location);

        return identifier;
    }

    utility::Owned<Statement> AST::wrap(Statements&& statements)
    {
        assert(!statements.empty());

        if (statements.size() == 1 && statements.front()->isCompound())
        {
            return std::move(statements.front());
        }

        core::Location location = statements.front()->location;

        for (auto& statement : statements)
        {
            location.extend(statement->location);
        }

        return utility::makeOwned<Block>(std::move(statements), location);
    }

    utility::Owned<Statement> AST::wrap(utility::Owned<Statement> statement)
    {
        return wrap(toStatements(std::move(statement)));
    }

    template<typename NodeType>
    void AST::traceVisit(NodeType const& node)
    {
        if (!reporter_.isTraceEnabled()) return;

        reporter_.trace(diagnostics::ReduceNode, node.location)
            << "visit " << summarize(node);
    }

    void AST::preVisit(ast::File const& file)
    {
        traceVisit(file);
    }

    void AST::preVisit(ast::MatchCase const& match_case)
    {
        traceVisit(match_case);
    }

    void AST::preVisit(ast::Declaration const& declaration)
    {
        traceVisit(declaration);
    }

    void AST::preVisit(ast::Statement const& statement)
    {
        traceVisit(statement);
    }

    void AST::preVisit(ast::Expression const& expression)
    {
        traceVisit(expression);
    }

    utility::Owned<MatchCase> AST::doVisit(ast::MatchCase const& match_case)
    {
        utility::List<utility::Owned<Expression>> patterns;
        for (auto& pattern : match_case.patterns)
        {
            patterns.emplace_back(reduce(*pattern));
        }

        utility::Owned<Statement> body = wrap(reduce(*match_case.body));

        return utility::makeOwned<MatchCase>(
            std::move(patterns),
            match_case.default_pattern_location,
            std::move(body),
            match_case.location
        );
    }

    void AST::doVisit(ast::MatchExpressionCase const&)
    {
        // This is handled inside visit(ast::MatchExpression)

        assert(false);
    }
}
