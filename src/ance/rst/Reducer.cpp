#include "Reducer.h"

#include <variant>

#include <llvm/IR/Instruction.h>

#include "Diagnostics.h"
#include "Printer.h"

#include "ance/ast/Node.h"
#include "ance/ast/Parser.h"
#include "ance/ast/RstConverter.h"
#include "ance/core/Constants.h"
#include "ance/rst/Node.h"

struct ance::rst::Reducer::Implementation
{
    explicit Implementation(
        sources::SourceTree& source_tree,
        core::Reporter&      reporter,
        core::Context&       context
    )
        : source_tree_(source_tree),
          reporter_(reporter),
          parser_(source_tree, reporter, context),
          context_(context)
    {}

    using Statements = utility::List<utility::Owned<Statement>>;

    static Statements toStatements(utility::Owned<Statement> statement)
    {
        Statements statements;
        statements.emplace_back(std::move(statement));
        return statements;
    }

    class AST final : public ast::RstConverter
    {
      public:
        using RstConverter::visit;

        explicit AST(core::Reporter& reporter) : reporter_(reporter) {}
        ~AST() override = default;

        class SBuilder final
        {
          public:
            explicit SBuilder(AST& ast) : ast_(ast) {}

            void pushReduction(ast::Statement const& statement)
            {
                pushStatement(ast_.reduce(statement));
            }

            void pushStatement(utility::Owned<Statement> statement)
            {
                statements_.emplace_back(std::move(statement));
            }

            Statements&& take()
            {
                return std::move(statements_);
            }

          private:
            AST& ast_;

            Statements statements_;
        };

        class EBuilder final
        {
          public:
            explicit EBuilder(AST& ast, core::Location const& location)
                : ast_(ast),
                  location_(location)
            {}

            core::Identifier pushAnonymousBind(
                utility::Owned<Expression>                    type,
                core::VariabilityModifier const               variability,
                core::Assigner const                          assigner,
                utility::Optional<utility::Owned<Expression>> definition
            )
            {
                core::Identifier const identifier =
                    ast_.getAnonymousIdentifier(location_);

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

            void pushAnonymousBindAndSetAsResult(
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

            [[nodiscard]] utility::Owned<Expression> createAccess(
                core::Identifier const& identifier
            )
            {
                return utility::makeOwned<Access>(identifier, location_);
            }

            [[nodiscard]] utility::Owned<Expression> createAccessToResult()
            {
                assert(result_.hasValue());

                return createAccess(result_.value());
            }

            utility::Owned<Statement> createAssignment(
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

            utility::Owned<Statement> createAssignmentToResult(
                core::Assigner const       assigner,
                utility::Owned<Expression> value
            )
            {
                assert(result_.hasValue());
                return createAssignment(result_.value(), assigner, std::move(value));
            }

            utility::Owned<Statement> createReductionAssignmentToResult(
                core::Assigner const   assigner,
                ast::Expression const& expression
            )
            {
                assert(result_.hasValue());
                return createAssignmentToResult(assigner, ast_.reduce(expression));
            }

            void pushStatement(utility::Owned<Statement> statement)
            {
                statements_.emplace_back(std::move(statement));
            }

            utility::Owned<Expression> take()
            {
                return utility::makeOwned<BlockExpression>(
                    std::move(statements_),
                    createAccessToResult(),
                    location_
                );
            }

          private:
            AST&           ast_;
            core::Location location_;

            Statements                          statements_;
            utility::Optional<core::Identifier> result_;
        };

        utility::Owned<File> reduce(ast::File const& file)
        {
            return visit(file);
        }

        utility::Owned<Declaration> reduce(ast::Declaration const& declaration)
        {
            return visit(declaration);
        }

        utility::Owned<Statement> reduce(ast::Statement const& statement)
        {
            (void) reporter_; //todo: use reporter or remove from reducer at some point

            return visit(statement);
        }

        utility::Owned<Expression> reduce(ast::Expression const& expression)
        {
            return visit(expression);
        }

        [[nodiscard]] utility::Owned<Parameter> reduce(ast::Parameter const& parameter)
        {
            return visit(parameter);
        }

        [[nodiscard]] utility::Owned<Expression> createLambda(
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

        core::Identifier getAnonymousIdentifier(core::Location const& location)
        {
            std::string const id =
                std::format("anonymous<{}>", anonymous_variable_counter_++);
            core::Identifier const identifier = core::Identifier::make(id, location);

            return identifier;
        }

        static utility::Owned<Statement> wrap(Statements&& statements)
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

        static utility::Owned<Statement> wrap(utility::Owned<Statement> statement)
        {
            return wrap(toStatements(std::move(statement)));
        }

      protected:
        using RstConverter::doVisit;

        template<typename NodeType>
        void traceVisit(NodeType const& node)
        {
            if (!reporter_.isTraceEnabled()) return;

            reporter_.trace(diagnostics::ReduceNode, node.location)
                << "visit " << summarize(node);
        }

        void preVisit(ast::File const& file) override
        {
            traceVisit(file);
        }

        void preVisit(ast::MatchCase const& match_case) override
        {
            traceVisit(match_case);
        }

        void preVisit(ast::Declaration const& declaration) override
        {
            traceVisit(declaration);
        }

        void preVisit(ast::Statement const& statement) override
        {
            traceVisit(statement);
        }

        void preVisit(ast::Expression const& expression) override
        {
            traceVisit(expression);
        }

        utility::Owned<Declaration> doVisit(ast::ErrorDeclaration const& error) override
        {
            return utility::makeOwned<RunnableDeclaration>(
                utility::makeOwned<ErrorStatement>(error.location),
                error.location
            );
        }

        utility::Owned<Declaration> doVisit(
            ast::RunnableDeclaration const& runnable
        ) override
        {
            return utility::makeOwned<RunnableDeclaration>(
                wrap(reduce(*runnable.body)),
                runnable.location
            );
        }

        utility::Owned<Declaration> doVisit(
            ast::FunctionDeclaration const& function_declaration
        ) override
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

        utility::Owned<Statement> doVisit(ast::If const& if_statement) override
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

        utility::Owned<Statement> doVisit(ast::Loop const& loop) override
        {
            return utility::makeOwned<Loop>(wrap(reduce(*loop.body)), loop.location);
        }

        utility::Owned<Statement> doVisit(ast::Return const& return_statement) override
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

        utility::Owned<Statement> doVisit(ast::While const& while_statement) override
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

            return utility::makeOwned<Loop>(
                wrap(builder.take()),
                while_statement.location
            );
        }

        utility::Owned<Expression> doVisit(ast::And const& and_expression) override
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

        utility::Owned<Expression> doVisit(ast::Or const& or_expression) override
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

        utility::Owned<Expression> doVisit(ast::Lambda const& lambda) override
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

        utility::Owned<Expression> doVisit(
            ast::ExpressionLambda const& expression_lambda
        ) override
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

        utility::Owned<Expression> doVisit(
            ast::IfExpression const& if_expression
        ) override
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

            utility::Owned<Statement> then_part =
                builder.createReductionAssignmentToResult(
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

        utility::Owned<Expression> doVisit(
            ast::MatchExpression const& match_expression
        ) override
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

                utility::Owned<Statement> body =
                    builder.createReductionAssignmentToResult(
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

        utility::Owned<MatchCase> doVisit(ast::MatchCase const& match_case) override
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

        void doVisit(ast::MatchExpressionCase const&) override
        {
            // This is handled inside visit(ast::MatchExpression)

            assert(false);
        }

      private:
        core::Reporter& reporter_;

        size_t anonymous_variable_counter_ = 0;
    };

    utility::Optional<utility::Owned<Statement>> reduceOrderedFile(
        std::filesystem::path const& file
    ) // todo: reduce duplication with below (template)
    {
        reporter_.trace(diagnostics::ReduceFileEnter, core::Location::nowhere())
            << "reduce ordered file enter {file='" << file.string() << "'}";

        (void) source_tree_; //todo: use or remove

        utility::Optional<utility::Owned<ast::Statement>> parsed =
            parser_.parseOrderedFile(file);

        if (!parsed.hasValue())
        {
            reporter_.trace(diagnostics::ReduceFileExit, core::Location::nowhere())
                << "reduce ordered file exit {file='" << file.string()
                << "', status=no-parse}";

            return std::nullopt;
        }

        utility::Owned<AST> ast        = utility::makeOwned<AST>(reporter_);
        Statements          statements = toStatements(ast->reduce(**parsed));

        auto block =
            utility::makeOwned<Block>(std::move(statements), parsed.value()->location);

        context_.print<Printer>(*block, "rst", file);

        if (reporter_.isFailed())
        {
            reporter_.trace(diagnostics::ReduceFileExit, core::Location::nowhere())
                << "reduce ordered file exit {file='" << file.string()
                << "', status=fail}";

            return std::nullopt;
        }

        reporter_.trace(diagnostics::ReduceFileExit, core::Location::nowhere())
            << "reduce ordered file exit {file='" << file.string() << "', status=ok}";

        return block;
    }

    utility::Optional<utility::Owned<File>> reduceUnorderedFile(
        std::filesystem::path const& file
    )
    {
        reporter_.trace(diagnostics::ReduceFileEnter, core::Location::nowhere())
            << "reduce unordered file enter {file='" << file.string() << "'}";

        utility::Optional<utility::Owned<ast::File>> parsed =
            parser_.parseUnorderedFile(file);
        if (!parsed.hasValue())
        {
            reporter_.trace(diagnostics::ReduceFileExit, core::Location::nowhere())
                << "reduce unordered file exit {file='" << file.string()
                << "', status=no-parse}";

            return std::nullopt;
        }

        utility::Owned<AST>  ast = utility::makeOwned<AST>(reporter_);
        utility::Owned<File> rst = ast->reduce(**parsed);

        context_.print<Printer>(*rst, "rst", file);

        if (reporter_.isFailed())
        {
            reporter_.trace(diagnostics::ReduceFileExit, core::Location::nowhere())
                << "reduce unordered file exit {file='" << file.string()
                << "', status=fail}";

            return std::nullopt;
        }

        reporter_.trace(diagnostics::ReduceFileExit, core::Location::nowhere())
            << "reduce unordered file exit {file='" << file.string() << "', status=ok}";

        return rst;
    }

    utility::Optional<utility::Owned<Declaration>> reduceDeclaration(
        std::string const& code,
        std::string const& id
    )
    {
        reporter_.trace(diagnostics::ReduceDeclarationEnter, core::Location::nowhere())
            << "reduce declaration enter {id=" << id << ", code_size=" << code.size()
            << "}";

        utility::Optional<utility::Owned<ast::Declaration>> parsed =
            parser_.parseDeclaration(code, id);
        if (!parsed.hasValue())
        {
            reporter_.trace(diagnostics::ReduceDeclarationExit, core::Location::nowhere())
                << "reduce declaration exit {id=" << id << ", status=no-parse}";

            return std::nullopt;
        }

        utility::Owned<AST>         ast         = utility::makeOwned<AST>(reporter_);
        utility::Owned<Declaration> declaration = ast->reduce(**parsed);

        context_.print<Printer>(*declaration, "rst", std::filesystem::path("core") / id);

        if (reporter_.isFailed())
        {
            reporter_.trace(diagnostics::ReduceDeclarationExit, core::Location::nowhere())
                << "reduce declaration exit {id=" << id << ", status=fail}";

            return std::nullopt;
        }

        reporter_.trace(diagnostics::ReduceDeclarationExit, core::Location::nowhere())
            << "reduce declaration exit {id=" << id << ", status=ok}";

        return declaration;
    }

  private:
    sources::SourceTree& source_tree_;
    core::Reporter&      reporter_;
    ast::Parser          parser_;
    core::Context&       context_;
};

ance::rst::Reducer::Reducer(
    sources::SourceTree& source_tree,
    core::Reporter&      reporter,
    core::Context&       context
)
    : implementation_(utility::makeOwned<Implementation>(source_tree, reporter, context))
{}

ance::rst::Reducer::~Reducer() = default;

ance::utility::Optional<ance::utility::Owned<ance::rst::Statement>> ance::rst::Reducer::
    reduceOrderedFile(std::filesystem::path const& file)
{
    return implementation_->reduceOrderedFile(file);
}

ance::utility::Optional<ance::utility::Owned<ance::rst::File>> ance::rst::Reducer::
    reduceUnorderedFile(std::filesystem::path const& file)
{
    return implementation_->reduceUnorderedFile(file);
}

ance::utility::Optional<ance::utility::Owned<ance::rst::Declaration>> ance::rst::Reducer::
    reduceDeclaration(std::string const& code, std::string const& id)
{
    return implementation_->reduceDeclaration(code, id);
}
