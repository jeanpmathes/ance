#include "ance/ast/Parser.ErrorHandling.h"

#include <stdexcept>

#include <boost/locale/encoding_utf.hpp>

#include "anceLexer.h"
#include "anceParser.h"

#include "ance/core/Reporter.h"

#include "ance/sources/SourceFile.h"

#include "ance/ast/Diagnostics.h"

namespace ance::ast::parsing
{
    size_t getUtf32Length(std::string const& utf8)
    {
        return boost::locale::conv::utf_to_utf<char32_t>(utf8).size();
    }

    ErrorHandler::ErrorHandler(
        core::Reporter&            reporter,
        sources::SourceFile const* source_file,
        grammar::anceParser&       parser
    )
        : reporter_(reporter),
          source_file_(source_file),
          parser_(parser)
    {}

    antlr4::BaseErrorListener* ErrorHandler::lexerErrorListener()
    {
        return &lexer_error_listener_;
    }

    antlr4::BaseErrorListener* ErrorHandler::parserErrorListener()
    {
        return &parser_error_listener_;
    }

    std::shared_ptr<ErrorHandler::ParserErrorStrategy> ErrorHandler::parserErrorStrategy()
    {
        return parser_error_strategy_;
    }

    void ErrorHandler::LexerErrorListener::syntaxError(
        antlr4::Recognizer*,
        antlr4::Token*,
        size_t const,
        size_t const,
        std::string const& msg,
        std::exception_ptr const
    )
    {
        throw std::logic_error("Unhandled lexer error: " + msg);
    }

    ErrorHandler::ParserErrorListener::ParserErrorListener(ErrorHandler& parent)
        : parent_(parent)
    {}

    core::Location ErrorHandler::ParserErrorListener::location(
        size_t const line,
        size_t const char_position
    ) const
    {
        if (parent_.source_file_ == nullptr) return core::Location::core();

        return core::Location::simple(line, char_position, parent_.source_file_->index());
    }

    void ErrorHandler::ParserErrorListener::syntaxError(
        antlr4::Recognizer*,
        antlr4::Token*     offending_symbol,
        size_t const       line,
        size_t const       char_position,
        std::string const& msg,
        std::exception_ptr const
    )
    {
        ErrorSite const site = locateErrorSite(offending_symbol, line, char_position + 1);

        if (reportIfUnexpectedCharacter(site)) return;
        if (reportIfUnexpectedEndOfFile(site)) return;
        if (reportIfExtraTopLevelStatement(site)) return;
        if (reportIfMissingSemicolon(site)) return;
        if (reportIfClosingBracketMismatch(site)) return;
        if (reportIfExpectedToken(site)) return;
        if (reportIfUnexpectedToken(site)) return;

        throw std::logic_error("Unhandled parser error: " + msg);
    }

    ErrorHandler::ParserErrorListener::ErrorSite ErrorHandler::ParserErrorListener::
        locateErrorSite(
            antlr4::Token* offending_symbol,
            size_t         line,
            size_t         char_position
        ) const
    {
        antlr4::TokenStream* tokens          = parent_.parser_.getTokenStream();
        antlr4::Token*       previous_symbol = tokens->LT(-1);
        antlr4::Token*       next_symbol     = tokens->LT(
            static_cast<ssize_t>(offending_symbol->getTokenIndex())
            - static_cast<ssize_t>(tokens->index()) + 2
        );

        size_t previous_line          = line;
        size_t previous_char_position = char_position;

        if (previous_symbol)
        {
            previous_line          = previous_symbol->getLine();
            previous_char_position = previous_symbol->getCharPositionInLine()
                                   + getUtf32Length(previous_symbol->getText());

            if (offending_symbol->getType() == antlr4::Token::EOF)
            {
                line          = previous_line;
                char_position = previous_char_position;
            }
        }

        return {
            .offending_symbol      = offending_symbol,
            .next_symbol           = next_symbol,
            .at_offending_symbol   = location(line, char_position),
            .after_previous_symbol = location(previous_line, previous_char_position + 1),
            .expected_tokens       = parent_.parser_.getExpectedTokens()
        };
    }

    bool ErrorHandler::ParserErrorListener::reportIfUnexpectedCharacter(
        ErrorSite const& site
    ) const
    {
        if (site.offending_symbol->getType() != grammar::anceLexer::ERROR_CHAR)
            return false;

        parent_.reporter_.error(
            diagnostics::UnexpectedCharacter,
            site.at_offending_symbol
        ) << "Unexpected character";
        return true;
    }

    bool ErrorHandler::ParserErrorListener::reportIfUnexpectedEndOfFile(
        ErrorSite const& site
    ) const
    {
        if (site.offending_symbol->getType() != grammar::anceLexer::EOF) return false;

        parent_.reporter_.error(
            diagnostics::UnexpectedEndOfFile,
            site.at_offending_symbol
        ) << "Unexpected end of file";
        return true;
    }

    bool ErrorHandler::ParserErrorListener::reportIfExtraTopLevelStatement(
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

    bool ErrorHandler::ParserErrorListener::reportIfMissingSemicolon(
        ErrorSite const& site
    ) const
    {
        if (static_cast<size_t>(site.expected_tokens.getSingleElement())
            != grammar::anceLexer::SEMICOLON)
            return false;

        parent_.reporter_.error(diagnostics::MissingSemicolon, site.after_previous_symbol)
            << "Missing semicolon";
        return true;
    }

    bool ErrorHandler::ParserErrorListener::reportIfClosingBracketMismatch(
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

    bool ErrorHandler::ParserErrorListener::reportIfExpectedToken(
        ErrorSite const& site
    ) const
    {
        if (site.expected_tokens.size() != 1) return false;

        antlr4::dfa::Vocabulary const& vocabulary = parent_.parser_.getVocabulary();
        auto const                     expected_token =
            static_cast<size_t>(site.expected_tokens.getSingleElement());

        std::string expected_text(vocabulary.getLiteralName(expected_token));
        if (expected_text.empty())
            expected_text = vocabulary.getSymbolicName(expected_token);

        parent_.reporter_.error(diagnostics::ExpectedToken, site.at_offending_symbol)
            << "Unexpected input; expected " << expected_text;
        return true;
    }

    bool ErrorHandler::ParserErrorListener::reportIfUnexpectedToken(
        ErrorSite const& site
    ) const
    {
        if (site.expected_tokens.isEmpty()) return false;

        parent_.reporter_.error(diagnostics::UnexpectedToken, site.at_offending_symbol)
            << "Unexpected token '" << site.offending_symbol->getText() << "'";
        return true;
    }

    void ErrorHandler::ParserErrorStrategy::recover(
        antlr4::Parser*          recognizer,
        std::exception_ptr const error
    )
    {
        beginErrorCondition(recognizer);

        antlr4::ParserRuleContext* context           = recognizer->getContext();
        bool const                 at_recovery_point = isRecoveryPoint(context);

        while (true)
        {
            context->exception = error;
            if (isRecoveryPoint(context) || context->parent == nullptr) break;
            context = antlrcpp::downCast<antlr4::ParserRuleContext*>(context->parent);
        }

        if (!at_recovery_point) return;
        if (!is_follow_on_error_ && isOnlySemicolonMissingBeforeNextRule(recognizer))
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
            if (depth == 0 && type == grammar::anceLexer::CURLY_BRACKET_CLOSE) break;

            if (isOpen(type)) depth += 1;
            else if (isClose(type) && depth > 0) depth -= 1;

            recognizer->consume();
        }
    }

    void ErrorHandler::ParserErrorStrategy::reportError(
        antlr4::Parser*                     recognizer,
        antlr4::RecognitionException const& error
    )
    {
        is_follow_on_error_ = inErrorRecoveryMode(recognizer);
        DefaultErrorStrategy::reportError(recognizer, error);
    }

    antlr4::Token* ErrorHandler::ParserErrorStrategy::recoverInline(
        antlr4::Parser* recognizer
    )
    {
        throw antlr4::InputMismatchException(recognizer);
    }

    void ErrorHandler::ParserErrorStrategy::sync(antlr4::Parser* recognizer)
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

    bool ErrorHandler::ParserErrorStrategy::isOnlySemicolonMissingBeforeNextRule(
        antlr4::Parser* recognizer
    )
    {
        bool const expects_semicolon = recognizer->getExpectedTokens().contains(
            static_cast<size_t>(grammar::anceLexer::SEMICOLON)
        );

        antlr4::atn::ATN const& atn = recognizer->getATN();
        antlr4::atn::ATNState*  rule_start =
            atn.ruleToStartState[recognizer->getContext()->getRuleIndex()];
        bool const next_starts_rule =
            atn.nextTokens(rule_start).contains(recognizer->getTokenStream()->LA(1));

        return expects_semicolon && next_starts_rule;
    }

    bool ErrorHandler::ParserErrorStrategy::isRecoveryPoint(
        antlr4::ParserRuleContext const* context
    )
    {
        size_t const rule = context->getRuleIndex();
        return rule == grammar::anceParser::RuleStatement
            || rule == grammar::anceParser::RuleDeclaration
            || rule == grammar::anceParser::RuleOrderedScopeFile
            || rule == grammar::anceParser::RuleUnorderedScopeFile;
    }

    bool ErrorHandler::ParserErrorStrategy::isOpen(size_t const type)
    {
        return type == grammar::anceLexer::BRACKET_OPEN
            || type == grammar::anceLexer::SQUARE_BRACKET_OPEN
            || type == grammar::anceLexer::CURLY_BRACKET_OPEN;
    }

    bool ErrorHandler::ParserErrorStrategy::isClose(size_t const type)
    {
        return type == grammar::anceLexer::BRACKET_CLOSE
            || type == grammar::anceLexer::SQUARE_BRACKET_CLOSE
            || type == grammar::anceLexer::CURLY_BRACKET_CLOSE;
    }
}
