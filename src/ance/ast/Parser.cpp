#include "Parser.h"

#include <exception>
#include <memory>
#include <ranges>
#include <stdexcept>

#include <ANTLRInputStream.h>
#include <DefaultErrorStrategy.h>
#include <boost/locale/encoding_utf.hpp>
#include <utility>

#include "Diagnostics.h"
#include "Printer.h"
#include "ance/ast/Node.h"
#include "ance/core/BinaryOperator.h"
#include "ance/core/Context.h"
#include "ance/core/ExecutionModifier.h"
#include "ance/core/Identifier.h"
#include "ance/core/UnaryOperator.h"
#include "ance/sources/SourceFile.h"
#include "ance/sources/SourceTree.h"
#include "anceBaseVisitor.h"
#include "anceLexer.h"
#include "anceParser.h"

namespace ance::ast
{
    static size_t getUtf32Length(std::string const& utf8)
    {
        return boost::locale::conv::utf_to_utf<char32_t>(utf8).size();
    }

    namespace
    {
        class ErrorHandler
        {
          public:
            explicit ErrorHandler(
                core::Reporter&            reporter,
                sources::SourceFile const* source_file,
                grammar::anceParser&       parser
            )
                : reporter_(reporter),
                  source_file_(source_file),
                  parser_(parser)
            {}

          private:
            class LexerErrorListener final : public antlr4::BaseErrorListener
            {
                [[noreturn]] void syntaxError(
                    antlr4::Recognizer*,
                    antlr4::Token*,
                    size_t const,
                    size_t const,
                    std::string const& msg,
                    std::exception_ptr const
                ) override
                {
                    throw std::logic_error("Unhandled lexer error: " + msg);
                }
            };

            class ParserErrorListener final : public antlr4::BaseErrorListener
            {
              public:
                explicit ParserErrorListener(ErrorHandler& parent) : parent_(parent) {}

              private:
                [[nodiscard]] core::Location location(
                    size_t const line,
                    size_t const char_position
                ) const
                {
                    if (parent_.source_file_ == nullptr) return core::Location::core();

                    return core::Location::simple(
                        line,
                        char_position,
                        parent_.source_file_->index()
                    );
                }

                struct ErrorSite
                {
                    antlr4::Token*            offending_symbol;
                    antlr4::Token*            next_symbol;
                    core::Location            at_offending_symbol;
                    core::Location            after_previous_symbol;
                    antlr4::misc::IntervalSet expected_tokens;
                };

                void syntaxError(
                    antlr4::Recognizer*,
                    antlr4::Token*     offending_symbol,
                    size_t const       line,
                    size_t const       char_position,
                    std::string const& msg,
                    std::exception_ptr const
                ) override
                {
                    ErrorSite const site =
                        locateErrorSite(offending_symbol, line, char_position + 1);

                    if (reportIfUnexpectedCharacter(site)) return;
                    if (reportIfUnexpectedEndOfFile(site)) return;
                    if (reportIfExtraTopLevelStatement(site)) return;
                    if (reportIfMissingSemicolon(site)) return;
                    if (reportIfClosingBracketMismatch(site)) return;
                    if (reportIfExpectedToken(site)) return;
                    if (reportIfUnexpectedToken(site)) return;

                    throw std::logic_error("Unhandled parser error: " + msg);
                }

                [[nodiscard]] ErrorSite locateErrorSite(
                    antlr4::Token* offending_symbol,
                    size_t         line,
                    size_t         char_position
                ) const
                {
                    antlr4::TokenStream* tokens = parent_.parser_.getTokenStream();
                    antlr4::Token*       previous_symbol = tokens->LT(-1);
                    antlr4::Token*       next_symbol     = tokens->LT(
                        static_cast<ssize_t>(offending_symbol->getTokenIndex())
                        - static_cast<ssize_t>(tokens->index()) + 2
                    );

                    size_t previous_line          = line;
                    size_t previous_char_position = char_position;

                    if (previous_symbol)
                    {
                        previous_line = previous_symbol->getLine();
                        previous_char_position =
                            previous_symbol->getCharPositionInLine()
                            + getUtf32Length(previous_symbol->getText());

                        if (offending_symbol->getType() == antlr4::Token::EOF)
                        {
                            line          = previous_line;
                            char_position = previous_char_position;
                        }
                    }

                    return {
                        .offending_symbol    = offending_symbol,
                        .next_symbol         = next_symbol,
                        .at_offending_symbol = location(line, char_position),
                        .after_previous_symbol =
                            location(previous_line, previous_char_position + 1),
                        .expected_tokens = parent_.parser_.getExpectedTokens()
                    };
                }

                [[nodiscard]] bool reportIfUnexpectedCharacter(
                    ErrorSite const& site
                ) const
                {
                    if (site.offending_symbol->getType()
                        != grammar::anceLexer::ERROR_CHAR)
                        return false;

                    parent_.reporter_.error(
                        diagnostics::UnexpectedCharacter,
                        site.at_offending_symbol
                    ) << "Unexpected character";
                    return true;
                }

                [[nodiscard]] bool reportIfUnexpectedEndOfFile(
                    ErrorSite const& site
                ) const
                {
                    if (site.offending_symbol->getType() != grammar::anceLexer::EOF)
                        return false;

                    parent_.reporter_.error(
                        diagnostics::UnexpectedEndOfFile,
                        site.at_offending_symbol
                    ) << "Unexpected end of file";
                    return true;
                }

                [[nodiscard]] bool reportIfExtraTopLevelStatement(
                    ErrorSite const& site
                ) const
                {
                    if (static_cast<size_t>(site.expected_tokens.getSingleElement())
                        != grammar::anceLexer::EOF)
                        return false;

                    parent_.reporter_.error(
                        diagnostics::ExtraTopLevelStatement,
                        site.at_offending_symbol
                    ) << "Multiple top-level statements in one file";
                    return true;
                }

                [[nodiscard]] bool reportIfMissingSemicolon(ErrorSite const& site) const
                {
                    if (static_cast<size_t>(site.expected_tokens.getSingleElement())
                        != grammar::anceLexer::SEMICOLON)
                        return false;

                    parent_.reporter_.error(
                        diagnostics::MissingSemicolon,
                        site.after_previous_symbol
                    ) << "Missing semicolon";
                    return true;
                }

                [[nodiscard]] bool reportIfClosingBracketMismatch(
                    ErrorSite const& site
                ) const
                {
                    bool const expects_closing_bracket =
                        site.expected_tokens.contains(
                            static_cast<size_t>(grammar::anceLexer::BRACKET_CLOSE)
                        )
                        || site.expected_tokens.contains(
                            static_cast<size_t>(grammar::anceLexer::CURLY_BRACKET_CLOSE)
                        )
                        || site.expected_tokens.contains(
                            static_cast<size_t>(grammar::anceLexer::SQUARE_BRACKET_CLOSE)
                        );

                    bool const expects_inner_closing_bracket =
                        site.expected_tokens.contains(
                            static_cast<size_t>(grammar::anceLexer::BRACKET_CLOSE)
                        )
                        || site.expected_tokens.contains(
                            static_cast<size_t>(grammar::anceLexer::SQUARE_BRACKET_CLOSE)
                        );

                    size_t const offending_type = site.offending_symbol->getType();
                    bool const   is_wrong_closing_bracket =
                        (offending_type == grammar::anceLexer::BRACKET_CLOSE
                         || offending_type == grammar::anceLexer::CURLY_BRACKET_CLOSE
                         || offending_type == grammar::anceLexer::SQUARE_BRACKET_CLOSE)
                        && !site.expected_tokens.contains(offending_type);
                    bool const is_semicolon_before_closing_bracket =
                        offending_type == grammar::anceLexer::SEMICOLON
                        && expects_inner_closing_bracket && site.next_symbol != nullptr
                        && !site.expected_tokens.contains(site.next_symbol->getType());

                    if (!expects_closing_bracket) return false;
                    if (!is_wrong_closing_bracket && !is_semicolon_before_closing_bracket)
                        return false;

                    parent_.reporter_.error(
                        diagnostics::ClosingBracketMismatch,
                        site.at_offending_symbol
                    ) << "Possibly missing or mismatched closing bracket";
                    return true;
                }

                [[nodiscard]] bool reportIfExpectedToken(ErrorSite const& site) const
                {
                    if (site.expected_tokens.size() != 1) return false;

                    antlr4::dfa::Vocabulary const& vocabulary =
                        parent_.parser_.getVocabulary();
                    auto const expected_token =
                        static_cast<size_t>(site.expected_tokens.getSingleElement());

                    std::string expected_text(vocabulary.getLiteralName(expected_token));
                    if (expected_text.empty())
                        expected_text = vocabulary.getSymbolicName(expected_token);

                    parent_.reporter_.error(
                        diagnostics::ExpectedToken,
                        site.at_offending_symbol
                    ) << "Unexpected input; expected "
                      << expected_text;
                    return true;
                }

                [[nodiscard]] bool reportIfUnexpectedToken(ErrorSite const& site) const
                {
                    if (site.expected_tokens.isEmpty()) return false;

                    parent_.reporter_.error(
                        diagnostics::UnexpectedToken,
                        site.at_offending_symbol
                    ) << "Unexpected token '"
                      << site.offending_symbol->getText() << "'";
                    return true;
                }

                ErrorHandler& parent_;
            };

            class ParserErrorStrategy final : public antlr4::DefaultErrorStrategy
            {
              public:
                void recover(
                    antlr4::Parser*          recognizer,
                    std::exception_ptr const error
                ) override
                {
                    beginErrorCondition(recognizer);

                    antlr4::ParserRuleContext* context = recognizer->getContext();
                    bool const at_recovery_point       = isRecoveryPoint(context);

                    while (true)
                    {
                        context->exception = error;
                        if (isRecoveryPoint(context) || context->parent == nullptr) break;
                        context = antlrcpp::downCast<antlr4::ParserRuleContext*>(
                            context->parent
                        );
                    }

                    if (!at_recovery_point) return;
                    if (!is_follow_on_error_
                        && isOnlySemicolonMissingBeforeNextRule(recognizer))
                        return;

                    auto* token_stream = recognizer->getTokenStream();
                    int   depth        = 0;

                    while (true)
                    {
                        size_t const type = token_stream->LA(1);

                        if (type == antlr4::Token::EOF) break;

                        if (depth == 0 && type == grammar::anceLexer::SEMICOLON)
                        {
                            recognizer->consume();
                            break;
                        }
                        if (depth == 0 && type == grammar::anceLexer::CURLY_BRACKET_CLOSE)
                            break;

                        if (isOpen(type)) depth += 1;
                        else if (isClose(type) && depth > 0) depth -= 1;

                        recognizer->consume();
                    }
                }

                void reportError(
                    antlr4::Parser*                     recognizer,
                    antlr4::RecognitionException const& error
                ) override
                {
                    is_follow_on_error_ = inErrorRecoveryMode(recognizer);
                    DefaultErrorStrategy::reportError(recognizer, error);
                }

                [[noreturn]] antlr4::Token* recoverInline(
                    antlr4::Parser* recognizer
                ) override
                {
                    throw antlr4::InputMismatchException(recognizer);
                }

                void sync(antlr4::Parser* recognizer) override
                {
                    if (inErrorRecoveryMode(recognizer)) return;

                    antlr4::atn::ATNState* state =
                        recognizer->getInterpreter<antlr4::atn::ParserATNSimulator>()
                            ->atn.states[recognizer->getState()];
                    antlr4::misc::IntervalSet const next_tokens =
                        recognizer->getATN().nextTokens(state);

                    if (next_tokens.contains(antlr4::Token::EPSILON)
                        || next_tokens.contains(recognizer->getTokenStream()->LA(1)))
                        return;

                    throw antlr4::InputMismatchException(recognizer);
                }

              private:
                static bool isOnlySemicolonMissingBeforeNextRule(
                    antlr4::Parser* recognizer
                )
                {
                    bool const expects_semicolon =
                        recognizer->getExpectedTokens().contains(
                            static_cast<size_t>(grammar::anceLexer::SEMICOLON)
                        );

                    antlr4::atn::ATN const& atn = recognizer->getATN();
                    antlr4::atn::ATNState*  rule_start =
                        atn.ruleToStartState[recognizer->getContext()->getRuleIndex()];
                    bool const next_starts_rule =
                        atn.nextTokens(rule_start)
                            .contains(recognizer->getTokenStream()->LA(1));

                    return expects_semicolon && next_starts_rule;
                }

                bool is_follow_on_error_ = false;

                static bool isRecoveryPoint(antlr4::ParserRuleContext const* context)
                {
                    size_t const rule = context->getRuleIndex();
                    return rule == grammar::anceParser::RuleStatement
                        || rule == grammar::anceParser::RuleDeclaration
                        || rule == grammar::anceParser::RuleOrderedScopeFile
                        || rule == grammar::anceParser::RuleUnorderedScopeFile;
                }

                static bool isOpen(size_t const type)
                {
                    return type == grammar::anceLexer::BRACKET_OPEN
                        || type == grammar::anceLexer::SQUARE_BRACKET_OPEN
                        || type == grammar::anceLexer::CURLY_BRACKET_OPEN;
                }

                static bool isClose(size_t const type)
                {
                    return type == grammar::anceLexer::BRACKET_CLOSE
                        || type == grammar::anceLexer::SQUARE_BRACKET_CLOSE
                        || type == grammar::anceLexer::CURLY_BRACKET_CLOSE;
                }
            };

          public:
            antlr4::BaseErrorListener* lexerErrorListener()
            {
                return &lexer_error_listener_;
            }

            antlr4::BaseErrorListener* parserErrorListener()
            {
                return &parser_error_listener_;
            }

            std::shared_ptr<ParserErrorStrategy> parserErrorStrategy()
            {
                return parser_error_strategy_;
            }

          private:
            LexerErrorListener  lexer_error_listener_;
            ParserErrorListener parser_error_listener_ {*this};

            std::shared_ptr<ParserErrorStrategy> parser_error_strategy_ =
                std::make_shared<ParserErrorStrategy>();

            core::Reporter&            reporter_;
            sources::SourceFile const* source_file_;
            grammar::anceParser&       parser_;
        };

    class SourceVisitor final : public grammar::anceBaseVisitor
    {
      public:
        SourceVisitor(utility::Optional<size_t> file_index, core::Reporter& reporter)
            : file_index_(std::move(file_index)),
              reporter_(reporter)
        {}

        ~SourceVisitor() override = default;

      private:
        [[nodiscard]] core::Location location(
            size_t const start_line,
            size_t const start_column,
            size_t const end_line,
            size_t const end_column
        ) const
        {
            if (!file_index_.hasValue()) return core::Location::core();

            return {start_line, start_column, end_line, end_column, file_index_.value()};
        }

        [[nodiscard]] core::Location location() const
        {
            if (!file_index_.hasValue()) return core::Location::core();

            return core::Location::file(file_index_.value());
        }

        core::Location location(antlr4::ParserRuleContext const* context) const
        {
            size_t const start_line   = context->getStart()->getLine();
            size_t const start_column = context->getStart()->getCharPositionInLine() + 1;

            size_t const end_line   = context->getStop()->getLine();
            size_t const end_column = context->getStop()->getCharPositionInLine()
                                    + getUtf32Length(context->getStop()->getText());
            // todo: check if -1 is needed for end_column

            return location(start_line, start_column, end_line, end_column);
        }

        core::Location location(antlr4::tree::TerminalNode* terminal_node) const
        {
            std::string const text = terminal_node->getText();

            auto const token = terminal_node->getSymbol();

            size_t const start_line   = token->getLine();
            size_t const start_column = token->getCharPositionInLine() + 1;

            size_t const end_line   = start_line;
            size_t const end_column = start_column + getUtf32Length(text) - 1;

            return location(start_line, start_column, end_line, end_column);
        }

        core::Identifier identifier(antlr4::tree::TerminalNode* terminal_node) const
        {
            return core::Identifier::make(
                terminal_node->getText(),
                location(terminal_node)
            );
        }

        utility::Optional<core::Identifier> optionalIdentifier(
            antlr4::tree::TerminalNode* terminal_node
        ) const
        {
            if (terminal_node == nullptr) return std::nullopt;
            return identifier(terminal_node);
        }

        // ReSharper disable once CppMemberFunctionMayBeConst
        core::Reporter::MessageBuilder trace(
            std::string_view const           node_name,
            antlr4::ParserRuleContext const* context
        )
        {
            auto message =
                reporter_.trace(diagnostics::ParseNode, core::Location::nowhere());

            message << "visit node " << node_name << " " << location(context);

            return message;
        }

      public:
        utility::Owned<File> expectFile(
            grammar::anceParser::UnorderedScopeFileContext* context
        )
        {
            if (context == nullptr)
                return utility::makeOwned<File>(
                    utility::List<utility::Owned<Declaration>> {},
                    location()
                );

            if (std::any const result = visit(context); result.has_value())
                return utility::wrap<File>(result);

            return utility::makeOwned<File>(
                utility::List<utility::Owned<Declaration>> {},
                location(context)
            );
        }

        template<typename T>
        utility::Owned<Declaration> expectDeclaration(T* context)
        {
            if (context == nullptr)
                return utility::makeOwned<ErrorDeclaration>(location());
            if (context->exception != nullptr)
                return utility::makeOwned<ErrorDeclaration>(location(context));

            if (std::any const result = visit(context); result.has_value())
                return utility::wrap<Declaration>(result);

            return utility::makeOwned<ErrorDeclaration>(location(context));
        }

        template<typename T>
        utility::Owned<Statement> expectStatement(T* context)
        {
            if (context == nullptr) return utility::makeOwned<ErrorStatement>(location());
            if (context->exception != nullptr)
                return utility::makeOwned<ErrorStatement>(location(context));

            if (std::any const result = visit(context); result.has_value())
                return utility::wrap<Statement>(result);

            return utility::makeOwned<ErrorStatement>(location(context));
        }

        template<typename T>
        utility::Owned<Expression> expectExpression(T* context)
        {
            if (context == nullptr)
                return utility::makeOwned<ErrorExpression>(location());
            if (context->exception != nullptr)
                return utility::makeOwned<ErrorExpression>(location(context));

            if (std::any const result = visit(context); result.has_value())
                return utility::wrap<Expression>(result);

            return utility::makeOwned<ErrorExpression>(location(context));
        }

        template<typename T, typename Context>
        utility::Optional<utility::Owned<T>> expect(Context* context)
        {
            if (context == nullptr) return std::nullopt;

            if (std::any const result = visit(context); result.has_value())
                return std::move(utility::wrap<T>(result));

            return std::nullopt;
        }

        utility::Owned<Parameter> expectParameter(
            grammar::anceParser::ParameterContext* context
        )
        {
            // todo: when Parameter becomes auxiliary as well, this would be replaced with the method above

            core::Identifier const     name     = identifier(context->IDENTIFIER());
            utility::Owned<Expression> type     = expectExpression(context->expression());
            core::Location const       location = this->location(context);

            return utility::makeOwned<Parameter>(name, std::move(type), location);
        }

        utility::List<utility::Owned<Parameter>> expectParameters(
            std::vector<grammar::anceParser::ParameterContext*> const& contexts
        )
        {
            utility::List<utility::Owned<Parameter>> parameters;
            for (grammar::anceParser::ParameterContext* context : contexts)
                parameters.push_back(expectParameter(context));

            return parameters;
        }

        core::UnaryOperator expectUnaryOperator(
            grammar::anceParser::UnaryOperatorContext* context
        )
        {
            if (context == nullptr) return core::UnaryOperator::UNSPECIFIED;

            if (std::any const result = visit(context); result.has_value())
                return std::any_cast<core::UnaryOperator>(result);

            return core::UnaryOperator::UNSPECIFIED;
        }

        core::BinaryOperator expectBinaryOperator(
            grammar::anceParser::BinaryOperatorMultiplicativeContext* context
        )
        {
            if (context == nullptr) return core::BinaryOperator::UNSPECIFIED;

            if (std::any const result = visit(context); result.has_value())
                return std::any_cast<core::BinaryOperator>(result);

            return core::BinaryOperator::UNSPECIFIED;
        }

        core::BinaryOperator expectBinaryOperator(
            grammar::anceParser::BinaryOperatorAdditiveContext* context
        )
        {
            if (context == nullptr) return core::BinaryOperator::UNSPECIFIED;

            if (std::any const result = visit(context); result.has_value())
                return std::any_cast<core::BinaryOperator>(result);

            return core::BinaryOperator::UNSPECIFIED;
        }

        core::BinaryOperator expectBinaryOperator(
            grammar::anceParser::BinaryOperatorRelationalContext* context
        )
        {
            if (context == nullptr) return core::BinaryOperator::UNSPECIFIED;

            if (std::any const result = visit(context); result.has_value())
                return std::any_cast<core::BinaryOperator>(result);

            return core::BinaryOperator::UNSPECIFIED;
        }

        core::BinaryOperator expectBinaryOperator(
            grammar::anceParser::BinaryOperatorEqualityContext* context
        )
        {
            if (context == nullptr) return core::BinaryOperator::UNSPECIFIED;

            if (std::any const result = visit(context); result.has_value())
                return std::any_cast<core::BinaryOperator>(result);

            return core::BinaryOperator::UNSPECIFIED;
        }

        core::BinaryOperator expectBinaryOperator(
            grammar::anceParser::BinaryOperatorContext* context
        )
        {
            if (context->binaryOperatorEquality() != nullptr)
                return expectBinaryOperator(context->binaryOperatorEquality());
            if (context->binaryOperatorRelational() != nullptr)
                return expectBinaryOperator(context->binaryOperatorRelational());
            if (context->binaryOperatorAdditive() != nullptr)
                return expectBinaryOperator(context->binaryOperatorAdditive());

            return expectBinaryOperator(context->binaryOperatorMultiplicative());
        }

        static size_t getBinaryOperatorPrecedence(
            grammar::anceParser::BinaryOperatorContext* context
        )
        {
            if (context->orOperator() != nullptr) return 1;
            if (context->andOperator() != nullptr) return 2;
            if (context->binaryOperatorEquality() != nullptr) return 3;
            if (context->binaryOperatorRelational() != nullptr) return 4;
            if (context->binaryOperatorAdditive() != nullptr) return 5;

            return 6;
        }

        utility::Owned<Expression> combine(
            utility::Owned<Expression>                  left,
            grammar::anceParser::BinaryOperatorContext* context,
            utility::Owned<Expression>                  right
        )
        {
            core::Location location = left->location;
            location.extend(right->location);

            if (context->orOperator() != nullptr)
            {
                bool const negated = context->orOperator()->NOT() != nullptr;
                return utility::makeOwned<Or>(
                    std::move(left),
                    negated,
                    std::move(right),
                    location
                );
            }

            if (context->andOperator() != nullptr)
            {
                bool const negated = context->andOperator()->NOT() != nullptr;
                return utility::makeOwned<And>(
                    std::move(left),
                    negated,
                    std::move(right),
                    location
                );
            }

            core::BinaryOperator const op = expectBinaryOperator(context);
            return utility::makeOwned<BinaryOperation>(
                std::move(left),
                op,
                std::move(right),
                location
            );
        }

        /// Combines a flat sequence of operands and binary operators into one expression, using precedence climbing.
        /// Operators of equal precedence group from left to right.
        /// \param operands The operands, one more than there are operators.
        /// \param operators The binary operators between the operands.
        utility::Owned<Expression> applyBinaryOperators(
            utility::List<utility::Owned<Expression>>                       operands,
            std::vector<grammar::anceParser::BinaryOperatorContext*> const& operators
        )
        {
            while (operands.size() < operators.size() + 1)
                operands.emplace_back(utility::makeOwned<ErrorExpression>(location()));

            size_t next_operator = 0;
            return climbPrecedence(
                std::move(operands.front()),
                0,
                operands,
                operators,
                next_operator
            );
        }

        /// Combines the left operand with the operators starting at next_operator, as long as their precedence is at
        /// least minimum_precedence. For example, with a minimum precedence of additive operators, a + b * c < d
        /// stops before the < and returns a + (b * c). Advances next_operator past all operators it used.
        utility::Owned<Expression> climbPrecedence(
            utility::Owned<Expression>                 left,
            size_t const                               minimum_precedence,
            utility::List<utility::Owned<Expression>>& operands,
            std::vector<grammar::anceParser::BinaryOperatorContext*> const& operators,
            size_t&                                                         next_operator
        )
        {
            while (next_operator < operators.size()
                   && getBinaryOperatorPrecedence(operators[next_operator])
                          >= minimum_precedence)
            {
                grammar::anceParser::BinaryOperatorContext* op = operators[next_operator];
                size_t const op_precedence = getBinaryOperatorPrecedence(op);

                next_operator += 1;
                utility::Owned<Expression> right = std::move(operands[next_operator]);

                while (next_operator < operators.size()
                       && getBinaryOperatorPrecedence(operators[next_operator])
                              > op_precedence)
                {
                    right = climbPrecedence(
                        std::move(right),
                        op_precedence + 1,
                        operands,
                        operators,
                        next_operator
                    );
                }

                left = combine(std::move(left), op, std::move(right));
            }

            return left;
        }

        /// Wraps the operand in the prefix operators written before it, so - not x becomes -(not x).
        utility::Owned<Expression> applyUnaryOperators(
            std::vector<grammar::anceParser::UnaryOperatorContext*> const& operators,
            utility::Owned<Expression>                                     operand
        )
        {
            for (grammar::anceParser::UnaryOperatorContext* op :
                 std::views::reverse(operators))
            {
                core::Location location = this->location(op);
                location.extend(operand->location);

                operand = utility::makeOwned<UnaryOperation>(
                    expectUnaryOperator(op),
                    std::move(operand),
                    location
                );
            }

            return operand;
        }

        /// Wraps the operand in the calls and subscripts written after it, so f(1)[2] becomes (f(1))[2].
        utility::Owned<Expression> applyPostfixOperators(
            utility::Owned<Expression>                                       operand,
            std::vector<grammar::anceParser::PostfixOperatorContext*> const& operators
        )
        {
            for (grammar::anceParser::PostfixOperatorContext* op : operators)
            {
                core::Location location = operand->location;
                location.extend(this->location(op));

                if (op->arguments() != nullptr)
                {
                    utility::List<utility::Owned<Expression>> arguments;
                    for (grammar::anceParser::ExpressionContext* argument :
                         op->arguments()->expression())
                        arguments.push_back(expectExpression(argument));

                    operand = utility::makeOwned<Call>(
                        std::move(operand),
                        std::move(arguments),
                        location
                    );
                    continue;
                }

                grammar::anceParser::ExpressionContext* index =
                    op->subscript() != nullptr ? op->subscript()->expression() : nullptr;

                operand = utility::makeOwned<Subscript>(
                    std::move(operand),
                    expectExpression(index),
                    location
                );
            }

            return operand;
        }

        core::Assigner expectAssigner(grammar::anceParser::AssignerContext* context)
        {
            if (context == nullptr) return core::Assigner::UNSPECIFIED;

            if (std::any const result = visit(context); result.has_value())
                return std::any_cast<core::Assigner>(result);

            return core::Assigner::UNSPECIFIED;
        }

        core::AccessModifier expectAccessModifier(
            grammar::anceParser::AccessModifierContext* context
        )
        {
            if (context == nullptr) return core::AccessModifier::PRIVATE_ACCESS;

            if (std::any const result = visit(context); result.has_value())
                return std::any_cast<core::AccessModifier>(result);

            return core::AccessModifier::PRIVATE_ACCESS;
        }

        core::ExecutionModifier expectExecutionModifier(
            grammar::anceParser::ExecutionModeContext* context
        )
        {
            if (context == nullptr) return core::ExecutionModifier::ANY_EXECUTION;

            if (std::any const result = visit(context); result.has_value())
                return std::any_cast<core::ExecutionModifier>(result);

            return core::ExecutionModifier::ANY_EXECUTION;
        }

        std::any visitUnorderedScopeFile(
            grammar::anceParser::UnorderedScopeFileContext* context
        ) override
        {
            trace("UnorderedScopeFile", context);

            utility::List<utility::Owned<Declaration>> declarations;

            for (grammar::anceParser::DeclarationContext* declaration :
                 context->declaration())
            {
                declarations.push_back(expectDeclaration(declaration));
            }

            File* file = new File(std::move(declarations), location(context));
            return file;
        }

        std::any visitOrderedScopeFile(
            grammar::anceParser::OrderedScopeFileContext* context
        ) override
        {
            trace("OrderedScopeFile", context);

            Statement* statement = utility::unwrap(expectStatement(context->statement()));
            return statement;
        }

        std::any visitRunnableDeclaration(
            grammar::anceParser::RunnableDeclarationContext* context
        ) override
        {
            trace("RunnableDeclaration", context);

            utility::Owned<Statement> body = expectStatement(context->statement());

            Declaration* declaration =
                new RunnableDeclaration(std::move(body), location(context));
            return declaration;
        }

        std::any visitNameDeclaration(
            grammar::anceParser::NameDeclarationContext* context
        ) override
        {
            trace("NameDeclaration", context);

            core::AccessModifier const access_modifier =
                expectAccessModifier(context->accessModifier());
            core::ExecutionModifier execution_modifier =
                expectExecutionModifier(context->executionMode());
            core::Identifier const     name = identifier(context->IDENTIFIER());
            utility::Owned<Expression> type = expectExpression(context->varType);

            if (execution_modifier != core::ExecutionModifier::ANY_EXECUTION)
            {
                reporter_.error(
                    diagnostics::UnsupportedFeature,
                    location(context->executionMode())
                ) << "Use of an execution modifier, which are not supported yet";
                execution_modifier = core::ExecutionModifier::ANY_EXECUTION;
            }

            core::Assigner assigner = core::Assigner::UNSPECIFIED;
            utility::Optional<utility::Owned<Expression>> expression;
            if (context->assigned != nullptr)
            {
                assigner   = expectAssigner(context->assigner());
                expression = expectExpression(context->assigned);
            }

            Declaration* declaration = new NameDeclaration(
                access_modifier,
                execution_modifier,
                name,
                std::move(type),
                assigner,
                std::move(expression),
                location(context)
            );
            return declaration;
        }

        std::any visitFunctionDeclaration(
            grammar::anceParser::FunctionDeclarationContext* context
        ) override
        {
            trace("FunctionDeclaration", context);

            core::AccessModifier const access_modifier =
                expectAccessModifier(context->accessModifier());
            core::ExecutionModifier execution_modifier =
                expectExecutionModifier(context->executionMode());
            core::Identifier const name = identifier(context->IDENTIFIER());

            if (execution_modifier != core::ExecutionModifier::ANY_EXECUTION)
            {
                reporter_.error(
                    diagnostics::UnsupportedFeature,
                    location(context->executionMode())
                ) << "Use of an execution modifier, which are not supported yet";
                execution_modifier = core::ExecutionModifier::ANY_EXECUTION;
            }

            utility::List<utility::Owned<Parameter>> parameters =
                expectParameters(context->parameter());

            utility::Optional<utility::Owned<Expression>> return_type;
            if (context->type != nullptr)
            {
                return_type = expectExpression(context->type);
            }

            utility::Owned<Statement> body = utility::Owned<Statement>(
                *createBlockStatement(context->statement(), location(context))
            );

            Declaration* declaration = new FunctionDeclaration(
                access_modifier,
                execution_modifier,
                name,
                std::move(parameters),
                std::move(return_type),
                std::move(body),
                location(context)
            );
            return declaration;
        }

        std::any visitBlockStatement(
            grammar::anceParser::BlockStatementContext* context
        ) override
        {
            trace("BlockStatement", context);

            Statement* statement =
                createBlockStatement(context->statement(), location(context));
            return statement;
        }

        std::any visitExpressionOrAssignmentStatement(
            grammar::anceParser::ExpressionOrAssignmentStatementContext* context
        ) override
        {
            trace("ExpressionOrAssignmentStatement", context);

            utility::Owned<Expression> expression = createStatementExpression(context);

            if (context->assigner() == nullptr)
            {
                Statement* statement =
                    new Independent(std::move(expression), location(context));
                return statement;
            }

            core::Assigner const       assigner = expectAssigner(context->assigner());
            utility::Owned<Expression> assigned = expectExpression(context->assigned);

            Statement* statement = new Assignment(
                std::move(expression),
                assigner,
                std::move(assigned),
                location(context)
            );
            return statement;
        }

        std::any visitBindStatement(
            grammar::anceParser::BindStatementContext* context
        ) override
        {
            trace("BindStatement", context);

            core::Identifier const          name = identifier(context->IDENTIFIER());
            core::VariabilityModifier const variability =
                context->VARIABLE() != nullptr ? core::VariabilityModifier::VARIABLE
                                               : core::VariabilityModifier::CONSTANT;
            utility::Owned<Expression> type = expectExpression(context->varType);

            core::Assigner assigner = core::Assigner::UNSPECIFIED;
            utility::Optional<utility::Owned<Expression>> expression;
            if (context->assigned != nullptr)
            {
                assigner   = expectAssigner(context->assigner());
                expression = expectExpression(context->assigned);
            }

            if (variability.isConstant() && !expression.hasValue())
            {
                reporter_.error(diagnostics::UninitializedConstant, location(context))
                    << "Constant declared without an initial value";
                expression = expectExpression(context->assigned);
            }

            Statement* statement = new Bind(
                name,
                variability,
                std::move(type),
                assigner,
                std::move(expression),
                location(context)
            );
            return statement;
        }

        std::any visitIfStatement(
            grammar::anceParser::IfStatementContext* context
        ) override
        {
            trace("IfStatement", context);

            utility::Owned<Expression> condition =
                expectExpression(context->expression());
            utility::Owned<Statement> true_part = expectStatement(context->trueBlock);

            utility::Optional<utility::Owned<Statement>> false_part;
            if (context->falseBlock != nullptr)
            {
                false_part = expectStatement(context->falseBlock);
            }

            Statement* statement = new If(
                std::move(condition),
                std::move(true_part),
                std::move(false_part),
                location(context)
            );
            return statement;
        }

        std::any visitLoopStatement(
            grammar::anceParser::LoopStatementContext* context
        ) override
        {
            trace("LoopStatement", context);

            utility::Owned<Statement> body = expectStatement(context->statement());

            Statement* statement = new Loop(std::move(body), location(context));
            return statement;
        }

        std::any visitBreakStatement(
            grammar::anceParser::BreakStatementContext* context
        ) override
        {
            trace("BreakStatement", context);

            Statement* statement = new Break(location(context));
            return statement;
        }

        std::any visitContinueStatement(
            grammar::anceParser::ContinueStatementContext* context
        ) override
        {
            trace("ContinueStatement", context);

            Statement* statement = new Continue(location(context));
            return statement;
        }

        std::any visitReturnStatement(
            grammar::anceParser::ReturnStatementContext* context
        ) override
        {
            trace("ReturnStatement", context);

            utility::Optional<utility::Owned<Expression>> value = {};
            if (context->expression() != nullptr)
                value = expectExpression(context->expression());

            Statement* statement = new Return(std::move(value), location(context));
            return statement;
        }

        std::any visitWhileStatement(
            grammar::anceParser::WhileStatementContext* context
        ) override
        {
            trace("WhileStatement", context);

            utility::Owned<Expression> condition =
                expectExpression(context->expression());
            utility::Owned<Statement> body = expectStatement(context->statement());

            Statement* statement =
                new While(std::move(condition), std::move(body), location(context));
            return statement;
        }

        std::any visitMatchStatement(
            grammar::anceParser::MatchStatementContext* context
        ) override
        {
            trace("MatchStatement", context);

            utility::Owned<Expression> value = expectExpression(context->expression());

            utility::List<utility::Owned<MatchCase>> cases;
            for (grammar::anceParser::MatchCaseContext* case_context :
                 context->matchCase())
            {
                utility::Optional<utility::Owned<MatchCase>> match_case =
                    expect<MatchCase>(case_context);
                if (match_case.hasValue())
                {
                    cases.push_back(std::move(match_case.value()));
                }
            }

            Statement* statement =
                new Match(std::move(value), std::move(cases), location(context));
            return statement;
        }

        std::any visitExpressionMatchCase(
            grammar::anceParser::ExpressionMatchCaseContext* context
        ) override
        {
            trace("ExpressionMatchCase", context);

            utility::List<utility::Owned<Expression>> patterns;
            for (grammar::anceParser::ExpressionContext* pattern_context :
                 context->expression())
            {
                patterns.push_back(expectExpression(pattern_context));
            }

            utility::Owned<Statement> code = expectStatement(context->statement());

            return new MatchCase(
                std::move(patterns),
                core::Location::nowhere(),
                std::move(code),
                location(context)
            );
        }

        std::any visitDefaultMatchCase(
            grammar::anceParser::DefaultMatchCaseContext* context
        ) override
        {
            trace("DefaultMatchCase", context);

            return new MatchCase(
                {},
                location(context->DEFAULT()),
                expectStatement(context->statement()),
                location(context)
            );
        }

        std::any visitEraseStatement(
            grammar::anceParser::EraseStatementContext* context
        ) override
        {
            trace("EraseStatement", context);

            core::Identifier const name = identifier(context->IDENTIFIER());

            Statement* statement = new Erase(name, location(context));
            return statement;
        }

        std::any visitAssertStatement(
            grammar::anceParser::AssertStatementContext* context
        ) override
        {
            trace("AssertStatement", context);

            utility::Owned<Expression> expression =
                expectExpression(context->expression());

            Statement* statement = new Assert(std::move(expression), location(context));
            return statement;
        }

        std::any visitExpression(grammar::anceParser::ExpressionContext* context) override
        {
            trace("Expression", context)
                << ", count(operand)=" << context->operand().size();

            if (context->ifExpression() != nullptr) return visit(context->ifExpression());

            if (context->lambdaArrowExpression() != nullptr)
                return visit(context->lambdaArrowExpression());

            utility::List<utility::Owned<Expression>> operands;
            for (grammar::anceParser::OperandContext* operand : context->operand())
                operands.push_back(expectExpression(operand));

            Expression* expression = utility::unwrap(
                applyBinaryOperators(std::move(operands), context->binaryOperator())
            );
            return expression;
        }

        std::any visitOperand(grammar::anceParser::OperandContext* context) override
        {
            trace("Operand", context);

            utility::Owned<Expression> operand =
                context->statementLikeExpression() != nullptr
                    ? expectExpression(context->statementLikeExpression())
                    : expectExpression(context->simpleExpression());

            Expression* expression = utility::unwrap(applyUnaryOperators(
                context->unaryOperator(),
                applyPostfixOperators(std::move(operand), context->postfixOperator())
            ));
            return expression;
        }

        std::any visitLambdaExpression(
            grammar::anceParser::LambdaExpressionContext* context
        ) override
        {
            trace("LambdaExpression", context);

            Expression* expression =
                utility::unwrap(expectExpression(context->lambdaBlockExpression()));
            return expression;
        }

        std::any visitLambdaBlockExpression(
            grammar::anceParser::LambdaBlockExpressionContext* context
        ) override
        {
            trace("LambdaBlockExpression", context);

            utility::List<utility::Owned<Parameter>> parameters =
                expectParameters(context->parameter());

            utility::Optional<utility::Owned<Expression>> return_type;
            if (context->type != nullptr)
            {
                return_type = expectExpression(context->type);
            }

            auto body = utility::Owned<Statement>(
                *createBlockStatement(context->statement(), location(context))
            );

            Expression* expression = new Lambda(
                optionalIdentifier(context->IDENTIFIER()),
                std::move(parameters),
                std::move(return_type),
                std::move(body),
                location(context)
            );
            return expression;
        }

        std::any visitLambdaArrowExpression(
            grammar::anceParser::LambdaArrowExpressionContext* context
        ) override
        {
            trace("LambdaArrowExpression", context);

            utility::List<utility::Owned<Parameter>> parameters =
                expectParameters(context->parameter());

            utility::Optional<utility::Owned<Expression>> return_type;
            if (context->type != nullptr)
            {
                return_type = expectExpression(context->type);
            }

            utility::Owned<Expression> body = expectExpression(context->body);

            Expression* expression = new ExpressionLambda(
                optionalIdentifier(context->IDENTIFIER()),
                std::move(parameters),
                std::move(return_type),
                std::move(body),
                location(context)
            );
            return expression;
        }

        std::any visitIntrinsicExpression(
            grammar::anceParser::IntrinsicExpressionContext* context
        ) override
        {
            trace("IntrinsicExpression", context);

            utility::Owned<Expression> name = expectExpression(context->name);

            utility::List<utility::Owned<Expression>> arguments;
            for (grammar::anceParser::ExpressionContext* expression :
                 context->expression())
            {
                if (expression == context->name) continue;

                arguments.push_back(expectExpression(expression));
            }

            Expression* expression =
                new Intrinsic(std::move(name), std::move(arguments), location(context));
            return expression;
        }

        std::any visitTypeOfExpression(
            grammar::anceParser::TypeOfExpressionContext* context
        ) override
        {
            trace("TypeOfExpression", context);

            utility::List<utility::Owned<Expression>> expressions;
            for (grammar::anceParser::ExpressionContext* expression :
                 context->expression())
            {
                expressions.push_back(expectExpression(expression));
            }

            Expression* expression =
                new TypeOf(std::move(expressions), location(context));
            return expression;
        }

        std::any visitArrayTypeExpression(
            grammar::anceParser::ArrayTypeExpressionContext* context
        ) override
        {
            trace("ArrayTypeExpression", context);

            utility::Owned<Expression> element_type = expectExpression(context->type);
            utility::Owned<Expression> length       = expectExpression(context->length);

            Expression* expression = new ArrayTypeConstructor(
                std::move(element_type),
                std::move(length),
                location(context)
            );
            return expression;
        }

        std::any visitArrayConstructorExpression(
            grammar::anceParser::ArrayConstructorExpressionContext* context
        ) override
        {
            trace("ArrayConstructorExpression", context);

            utility::Optional<utility::Owned<Expression>> element_type;
            if (context->type != nullptr)
            {
                element_type = expectExpression(context->type);
            }

            utility::List<utility::Owned<Expression>> elements;
            for (grammar::anceParser::ExpressionContext* expression_context :
                 context->expression())
            {
                if (expression_context == context->type) continue;

                elements.push_back(expectExpression(expression_context));
            }

            Expression* expression = new ArrayConstructor(
                std::move(element_type),
                std::move(elements),
                location(context)
            );
            return expression;
        }

        std::any visitIfExpression(
            grammar::anceParser::IfExpressionContext* context
        ) override
        {
            trace("IfExpression", context);

            utility::Owned<Expression> condition  = expectExpression(context->condition);
            utility::Owned<Expression> true_block = expectExpression(context->trueBlock);
            utility::Owned<Expression> false_block =
                expectExpression(context->falseBlock);

            Expression* expression = new IfExpression(
                std::move(condition),
                std::move(true_block),
                std::move(false_block),
                location(context)
            );
            return expression;
        }

        std::any visitMatchExpression(
            grammar::anceParser::MatchExpressionContext* context
        ) override
        {
            trace("MatchExpression", context);

            utility::Owned<Expression> value = expectExpression(context->value);

            utility::List<utility::Owned<MatchExpressionCase>> cases;
            for (grammar::anceParser::MatchExpressionCaseContext* case_context :
                 context->matchExpressionCase())
            {
                utility::Optional<utility::Owned<MatchExpressionCase>> match_case =
                    expect<MatchExpressionCase>(case_context);
                if (match_case.hasValue())
                {
                    cases.push_back(std::move(match_case.value()));
                }
            }

            Expression* expression = new MatchExpression(
                std::move(value),
                std::move(cases),
                location(context)
            );
            return expression;
        }

        std::any visitExpressionMatchExpressionCase(
            grammar::anceParser::ExpressionMatchExpressionCaseContext* context
        ) override
        {
            trace("ExpressionMatchExpressionCase", context);

            utility::List<utility::Owned<Expression>> patterns;
            for (grammar::anceParser::ExpressionContext* pattern_context :
                 context->expression())
            {
                patterns.push_back(expectExpression(pattern_context));
            }

            utility::Owned<Expression> expression = std::move(patterns.back());
            patterns.pop_back();

            return new MatchExpressionCase(
                std::move(patterns),
                core::Location::nowhere(),
                std::move(expression),
                location(context)
            );
        }

        std::any visitDefaultMatchExpressionCase(
            grammar::anceParser::DefaultMatchExpressionCaseContext* context
        ) override
        {
            trace("DefaultMatchExpressionCase", context);

            return new MatchExpressionCase(
                {},
                location(context->DEFAULT()),
                expectExpression(context->expression()),
                location(context)
            );
        }

        std::any visitBlockExpression(
            grammar::anceParser::BlockExpressionContext* context
        ) override
        {
            trace("BlockExpression", context);

            utility::List<utility::Owned<Statement>> statements;
            for (grammar::anceParser::StatementContext* statement : context->statement())
            {
                statements.push_back(expectStatement(statement));
            }

            utility::Optional<utility::Owned<Expression>> expression;
            if (context->expression() != nullptr)
            {
                expression = expectExpression(context->expression());
            }

            Expression* block_expression = new BlockExpression(
                std::move(statements),
                std::move(expression),
                location(context)
            );
            return block_expression;
        }

        std::any visitParenthesisExpression(
            grammar::anceParser::ParenthesisExpressionContext* context
        ) override
        {
            trace("ParenthesisExpression", context);

            Expression* expression = new Parenthesis(
                expectExpression(context->expression()),
                location(context)
            );
            return expression;
        }

        std::any visitAccessExpression(
            grammar::anceParser::AccessExpressionContext* context
        ) override
        {
            trace("AccessExpression", context);

            core::Identifier const accessed = identifier(context->IDENTIFIER());

            Expression* expression = new Access(accessed, location(context));
            return expression;
        }

        std::any visitHereExpression(
            grammar::anceParser::HereExpressionContext* context
        ) override
        {
            trace("HereExpression", context);

            Expression* expression = new Here(location(context));
            return expression;
        }

        std::any visitUnaryNot(grammar::anceParser::UnaryNotContext* context) override
        {
            trace("UnaryNot", context);

            core::UnaryOperator op = core::UnaryOperator::NOT;
            return op;
        }

        std::any visitUnaryBitwiseNot(
            grammar::anceParser::UnaryBitwiseNotContext* context
        ) override
        {
            trace("UnaryBitwiseNot", context);

            core::UnaryOperator op = core::UnaryOperator::BITWISE_NOT;
            return op;
        }

        std::any visitUnaryNegation(
            grammar::anceParser::UnaryNegationContext* context
        ) override
        {
            trace("UnaryNegation", context);

            core::UnaryOperator op = core::UnaryOperator::NEGATION;
            return op;
        }

        std::any visitMultiplication(
            grammar::anceParser::MultiplicationContext* context
        ) override
        {
            trace("Multiplication", context);

            core::BinaryOperator op = core::BinaryOperator::MULTIPLICATION;
            return op;
        }

        std::any visitDivision(grammar::anceParser::DivisionContext* context) override
        {
            trace("Division", context);

            core::BinaryOperator op = core::BinaryOperator::DIVISION;
            return op;
        }

        std::any visitRemainder(grammar::anceParser::RemainderContext* context) override
        {
            trace("Remainder", context);

            core::BinaryOperator op = core::BinaryOperator::REMAINDER;
            return op;
        }

        std::any visitAddition(grammar::anceParser::AdditionContext* context) override
        {
            trace("Addition", context);

            core::BinaryOperator op = core::BinaryOperator::ADDITION;
            return op;
        }

        std::any visitSubtraction(
            grammar::anceParser::SubtractionContext* context
        ) override
        {
            trace("Subtraction", context);

            core::BinaryOperator op = core::BinaryOperator::SUBTRACTION;
            return op;
        }

        std::any visitLessThan(grammar::anceParser::LessThanContext* context) override
        {
            trace("LessThan", context);

            core::BinaryOperator op = core::BinaryOperator::LESS_THAN;
            return op;
        }

        std::any visitLessThanOrEqual(
            grammar::anceParser::LessThanOrEqualContext* context
        ) override
        {
            trace("LessThanOrEqual", context);

            core::BinaryOperator op = core::BinaryOperator::LESS_THAN_OR_EQUAL;
            return op;
        }

        std::any visitGreaterThan(
            grammar::anceParser::GreaterThanContext* context
        ) override
        {
            trace("GreaterThan", context);

            core::BinaryOperator op = core::BinaryOperator::GREATER_THAN;
            return op;
        }

        std::any visitGreaterThanOrEqual(
            grammar::anceParser::GreaterThanOrEqualContext* context
        ) override
        {
            trace("GreaterThanOrEqual", context);

            core::BinaryOperator op = core::BinaryOperator::GREATER_THAN_OR_EQUAL;
            return op;
        }

        std::any visitEqual(grammar::anceParser::EqualContext* context) override
        {
            trace("Equal", context);

            core::BinaryOperator op = core::BinaryOperator::EQUAL;
            return op;
        }

        std::any visitNotEqual(grammar::anceParser::NotEqualContext* context) override
        {
            trace("NotEqual", context);

            core::BinaryOperator op = core::BinaryOperator::NOT_EQUAL;
            return op;
        }

        std::any visitTrue(grammar::anceParser::TrueContext* context) override
        {
            trace("True", context);

            Expression* expression = new BoolLiteral(true, location(context));
            return expression;
        }

        std::any visitFalse(grammar::anceParser::FalseContext* context) override
        {
            trace("False", context);

            Expression* expression = new BoolLiteral(false, location(context));
            return expression;
        }

        std::any visitSizeLiteral(
            grammar::anceParser::SizeLiteralContext* context
        ) override
        {
            trace("SizeLiteral", context);

            // todo: use llvm::APInt instead of size_t
            // todo: do all the validation of integer literals and stuff like whether they actually fit into their type

            Expression* expression =
                new SizeLiteral(context->getText(), location(context));
            return expression;
        }

        std::any visitHalfLiteral(
            grammar::anceParser::HalfLiteralContext* context
        ) override
        {
            trace("HalfLiteral", context);

            std::string text = context->getText();
            text             = text.substr(0, text.size() - 1); // Remove type suffix.

            Expression* expression =
                new FloatingPointLiteral(core::Precision::HALF, text, location(context));
            return expression;
        }

        std::any visitSingleLiteral(
            grammar::anceParser::SingleLiteralContext* context
        ) override
        {
            trace("SingleLiteral", context);

            std::string text = context->getText();
            text             = text.substr(0, text.size() - 1); // Remove type suffix.

            Expression* expression = new FloatingPointLiteral(
                core::Precision::SINGLE,
                text,
                location(context)
            );
            return expression;
        }

        std::any visitDoubleLiteral(
            grammar::anceParser::DoubleLiteralContext* context
        ) override
        {
            trace("DoubleLiteral", context);

            std::string text = context->getText();
            text             = text.substr(0, text.size() - 1); // Remove type suffix.

            Expression* expression = new FloatingPointLiteral(
                core::Precision::DOUBLE,
                text,
                location(context)
            );
            return expression;
        }

        std::any visitQuadLiteral(
            grammar::anceParser::QuadLiteralContext* context
        ) override
        {
            trace("QuadLiteral", context);

            std::string text = context->getText();
            text             = text.substr(0, text.size() - 1); // Remove type suffix.

            Expression* expression =
                new FloatingPointLiteral(core::Precision::QUAD, text, location(context));
            return expression;
        }

        std::any visitUnitLiteral(
            grammar::anceParser::UnitLiteralContext* context
        ) override
        {
            trace("UnitLiteral", context);

            Expression* expression = new UnitLiteral(location(context));
            return expression;
        }

        std::any visitStringLiteral(
            grammar::anceParser::StringLiteralContext* context
        ) override
        {
            trace("StringLiteral", context);

            std::string text = context->getText();
            text             = text.substr(1, text.size() - 2); // Remove quotes.

            Expression* expression = new StringLiteral(text, location(context));
            return expression;
        }

        std::any visitCopyAssigner(
            grammar::anceParser::CopyAssignerContext* context
        ) override
        {
            trace("CopyAssigner", context);

            core::Assigner assigner = core::Assigner::COPY_ASSIGNMENT;
            return assigner;
        }

        std::any visitPublic(grammar::anceParser::PublicContext* context) override
        {
            trace("Public", context);

            core::AccessModifier access_modifier = core::AccessModifier::PUBLIC_ACCESS;
            return access_modifier;
        }

        std::any visitPrivate(grammar::anceParser::PrivateContext* context) override
        {
            trace("Private", context);

            core::AccessModifier access_modifier = core::AccessModifier::PRIVATE_ACCESS;
            return access_modifier;
        }

        std::any visitExtern(grammar::anceParser::ExternContext* context) override
        {
            trace("Extern", context);

            core::AccessModifier access_modifier = core::AccessModifier::EXTERN_ACCESS;
            return access_modifier;
        }

        std::any visitCompileTime(
            grammar::anceParser::CompileTimeContext* context
        ) override
        {
            trace("CompileTime", context);

            core::ExecutionModifier execution_modifier =
                core::ExecutionModifier::COMPILETIME_EXECUTION;
            return execution_modifier;
        }

        std::any visitRuntime(grammar::anceParser::RuntimeContext* context) override
        {
            trace("Runtime", context);

            core::ExecutionModifier execution_modifier =
                core::ExecutionModifier::RUNTIME_EXECUTION;
            return execution_modifier;
        }

        std::any visitTerminal(antlr4::tree::TerminalNode*) override
        {
            assert(false); // Indicates a missing implementation of a node.

            return {};
        }

        Block* createBlockStatement(
            std::ranges::input_range auto&& statement_contexts,
            core::Location const&           source_location
        )
        {
            utility::List<utility::Owned<Statement>> statements;

            for (grammar::anceParser::StatementContext* statement : statement_contexts)
            {
                statements.push_back(expectStatement(statement));
            }

            return new Block(std::move(statements), source_location);
        }

        utility::Owned<Expression> createStatementExpression(
            grammar::anceParser::ExpressionOrAssignmentStatementContext* context
        )
        {
            if (context->lambdaArrowExpression() != nullptr)
                return expectExpression(context->lambdaArrowExpression());

            utility::List<utility::Owned<Expression>> operands;
            operands.push_back(applyPostfixOperators(
                expectExpression(context->simpleExpression()),
                context->postfixOperator()
            ));
            for (grammar::anceParser::OperandContext* operand : context->operand())
                operands.push_back(expectExpression(operand));

            return applyBinaryOperators(std::move(operands), context->binaryOperator());
        }

      private:
        utility::Optional<size_t> file_index_;
        core::Reporter&           reporter_;
    };
    }
}

struct ance::ast::Parser::Implementation
{
    explicit Implementation(
        sources::SourceTree& source_tree,
        core::Reporter&      reporter,
        core::Context&       context
    )
        : source_tree_(source_tree),
          reporter_(reporter),
          context_(context)
    {}

    template<typename Target, typename Code, typename Reader>
    utility::Optional<utility::Owned<Target>> parse(
        sources::SourceFile* source_file,
        std::string const&   id,
        Code&&               code,
        Reader&&             reader
    )
    {
        reporter_.trace(diagnostics::ParseEnter, core::Location::nowhere())
            << "parse enter {id=" << id << "}";

        utility::Optional<utility::Owned<Target>> result;

        if (source_file == nullptr || source_file->isOk())
        {
            auto i_stream = code();

            utility::Owned<antlr4::ANTLRInputStream> input =
                utility::makeOwned<antlr4::ANTLRInputStream>(i_stream);
            utility::Owned<grammar::anceLexer> lexer =
                utility::makeOwned<grammar::anceLexer>(input.get());
            utility::Owned<antlr4::CommonTokenStream> tokens =
                utility::makeOwned<antlr4::CommonTokenStream>(lexer.get());
            utility::Owned<grammar::anceParser> parser =
                utility::makeOwned<grammar::anceParser>(tokens.get());

            utility::Owned<ErrorHandler> error_handler =
                utility::makeOwned<ErrorHandler>(reporter_, source_file, *parser);

            lexer->removeErrorListeners();
            lexer->addErrorListener(error_handler->lexerErrorListener());

            parser->removeErrorListeners();
            parser->addErrorListener(error_handler->parserErrorListener());
            parser->setErrorHandler(error_handler->parserErrorStrategy());

            utility::Optional<size_t> file_index;
            if (source_file != nullptr) file_index = source_file->index();

            SourceVisitor visitor {file_index, reporter_};

            result = reader(parser.get(), visitor);
        }
        else
        {
            reporter_.error(
                diagnostics::FileReadFailed,
                core::Location::file(source_file->index())
            ) << "Failed to read file";
        }

        if (result.hasValue())
        {
            std::filesystem::path file_path;

            if (source_file != nullptr) file_path = source_file->getRelativePath();
            else file_path = std::filesystem::path("core") / id;

            context_.print<Printer>(**result, "ast", file_path);
        }

        if (reporter_.isFailed())
        {
            reporter_.trace(diagnostics::ParseExit, core::Location::nowhere())
                << "parse exit {id=" << id << ", status=fail}";

            result = std::nullopt;
        }
        else
        {
            reporter_.trace(diagnostics::ParseExit, core::Location::nowhere())
                << "parse exit {id=" << id << ", status=ok}";
        }

        return result;
    }

    utility::Optional<utility::Owned<File>> parseUnorderedFile(
        std::filesystem::path const& file_path
    ) // todo: reduce duplication with below (templates)
    {
        sources::SourceFile& source_file = source_tree_.addFile(file_path);

        return parse<File>(
            &source_file,
            "",
            [&source_file] {
                std::fstream
                    code; // todo: this appears to be a double read as addFile also reads the file
                code.open(source_file.getAbsolutePath());

                return code;
            },
            [](grammar::anceParser* parser, SourceVisitor& visitor) {
                return visitor.expectFile(parser->unorderedScopeFile());
            }
        );
    }

    utility::Optional<utility::Owned<Statement>> parseOrderedFile(
        std::filesystem::path const& file_path
    )
    {
        sources::SourceFile& source_file = source_tree_.addFile(file_path);

        return parse<Statement>(
            &source_file,
            "",
            [&source_file] {
                std::fstream
                    code; // todo: this appears to be a double read as addFile also reads the file
                code.open(source_file.getAbsolutePath());

                return code;
            },
            [](grammar::anceParser* parser, SourceVisitor& visitor) {
                return visitor.expectStatement(parser->orderedScopeFile());
            }
        );
    }

    utility::Optional<utility::Owned<Declaration>> parseDeclaration(
        std::string const& code,
        std::string const& id
    )
    {
        return parse<Declaration>(
            nullptr,
            id,
            [&code] { return std::istringstream(code); },
            [](grammar::anceParser* parser, SourceVisitor& visitor) {
                return visitor.expectDeclaration(parser->declaration());
            }
        );
    }

  private:
    sources::SourceTree& source_tree_;
    core::Reporter&      reporter_;
    core::Context&       context_;
};

ance::ast::Parser::Parser(
    sources::SourceTree& source_tree,
    core::Reporter&      reporter,
    core::Context&       context
)
    : implementation_(utility::makeOwned<Implementation>(source_tree, reporter, context))
{}

ance::ast::Parser::~Parser() = default;

ance::utility::Optional<ance::utility::Owned<ance::ast::File>> ance::ast::Parser::
    parseUnorderedFile(std::filesystem::path const& file)
{
    return implementation_->parseUnorderedFile(file);
}

ance::utility::Optional<ance::utility::Owned<ance::ast::Statement>> ance::ast::Parser::
    parseOrderedFile(std::filesystem::path const& file)
{
    return implementation_->parseOrderedFile(file);
}

ance::utility::Optional<ance::utility::Owned<ance::ast::Declaration>> ance::ast::Parser::
    parseDeclaration(std::string const& code, std::string const& id)
{
    return implementation_->parseDeclaration(code, id);
}
