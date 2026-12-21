#ifndef ANCE_RST_REDUCER_IMPLEMENTATION_H
#define ANCE_RST_REDUCER_IMPLEMENTATION_H

#include "ance/utility/Optional.h"
#include "ance/utility/Owners.h"

#include "ance/core/Reporter.h"

#include "ance/ast/Node.h"
#include "ance/ast/RstConverter.h"

#include "ance/rst/Node.h"

namespace ance::rst::reduction
{
    using Statements = utility::List<utility::Owned<Statement>>;

    Statements toStatements(utility::Owned<Statement> statement);

    class AST final : public ast::RstConverter
    {
      public:
        using RstConverter::visit;

        explicit AST(core::Reporter& reporter);
        ~AST() override = default;

        class SBuilder final
        {
          public:
            explicit SBuilder(AST& ast);

            void pushReduction(ast::Statement const& statement);

            void pushStatement(utility::Owned<Statement> statement);

            Statements&& take();

          private:
            AST& ast_;

            Statements statements_;
        };

        class EBuilder final
        {
          public:
            explicit EBuilder(AST& ast, core::Location const& location);

            core::Identifier pushAnonymousBind(
                utility::Owned<Expression>                    type,
                core::VariabilityModifier                     variability,
                core::Assigner                                assigner,
                utility::Optional<utility::Owned<Expression>> definition
            );

            void pushAnonymousBindAndSetAsResult(
                utility::Owned<Expression>                    type,
                core::VariabilityModifier                     variability,
                core::Assigner                                assigner,
                utility::Optional<utility::Owned<Expression>> definition
            );

            [[nodiscard]] utility::Owned<Expression> createAccess(
                core::Identifier const& identifier
            );

            [[nodiscard]] utility::Owned<Expression> createAccessToResult();

            utility::Owned<Statement> createAssignment(
                core::Identifier const&    identifier,
                core::Assigner             assigner,
                utility::Owned<Expression> value
            );

            utility::Owned<Statement> createAssignmentToResult(
                core::Assigner             assigner,
                utility::Owned<Expression> value
            );

            utility::Owned<Statement> createReductionAssignmentToResult(
                core::Assigner         assigner,
                ast::Expression const& expression
            );

            void pushStatement(utility::Owned<Statement> statement);

            utility::Owned<Expression> take();

          private:
            AST&           ast_;
            core::Location location_;

            Statements                          statements_;
            utility::Optional<core::Identifier> result_;
        };

        utility::Owned<File> reduce(ast::File const& file);

        utility::Owned<Declaration> reduce(ast::Declaration const& declaration);

        utility::Owned<Statement> reduce(ast::Statement const& statement);

        utility::Owned<Expression> reduce(ast::Expression const& expression);

        [[nodiscard]] utility::Owned<Parameter> reduce(ast::Parameter const& parameter);

        [[nodiscard]] utility::Owned<Expression> createLambda(
            utility::Optional<core::Identifier> const&                name,
            utility::List<utility::Owned<ast::Parameter>> const&      ast_parameters,
            utility::Optional<utility::Owned<ast::Expression>> const& ast_return_type,
            utility::Owned<Statement>                                 body,
            core::Location const&                                     location
        );

        core::Identifier getAnonymousIdentifier(core::Location const& location);

        static utility::Owned<Statement> wrap(Statements&& statements);

        static utility::Owned<Statement> wrap(utility::Owned<Statement> statement);

      protected:
        using RstConverter::doVisit;

        template<typename NodeType>
        void traceVisit(NodeType const& node);

        void preVisit(ast::File const& file) override;
        void preVisit(ast::MatchCase const& match_case) override;
        void preVisit(ast::Declaration const& declaration) override;
        void preVisit(ast::Statement const& statement) override;
        void preVisit(ast::Expression const& expression) override;

        utility::Owned<Declaration> doVisit(ast::ErrorDeclaration const& error) override;
        utility::Owned<Declaration> doVisit(
            ast::RunnableDeclaration const& runnable
        ) override;
        utility::Owned<Declaration> doVisit(
            ast::FunctionDeclaration const& function_declaration
        ) override;

        utility::Owned<Statement> doVisit(ast::If const& if_statement) override;
        utility::Owned<Statement> doVisit(ast::Loop const& loop) override;
        utility::Owned<Statement> doVisit(ast::Return const& return_statement) override;
        utility::Owned<Statement> doVisit(ast::While const& while_statement) override;

        utility::Owned<Expression> doVisit(ast::And const& and_expression) override;
        utility::Owned<Expression> doVisit(ast::Or const& or_expression) override;
        utility::Owned<Expression> doVisit(ast::Lambda const& lambda) override;
        utility::Owned<Expression> doVisit(
            ast::ExpressionLambda const& expression_lambda
        ) override;
        utility::Owned<Expression> doVisit(
            ast::IfExpression const& if_expression
        ) override;
        utility::Owned<Expression> doVisit(
            ast::MatchExpression const& match_expression
        ) override;

        utility::Owned<MatchCase> doVisit(ast::MatchCase const& match_case) override;
        void                      doVisit(ast::MatchExpressionCase const&) override;

      private:
        core::Reporter& reporter_;

        size_t anonymous_variable_counter_ = 0;
    };
}

#endif
