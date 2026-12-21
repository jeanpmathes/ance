#ifndef ANCE_AST_PARSER_ERRORHANDLING_H
#define ANCE_AST_PARSER_ERRORHANDLING_H

#include <exception>
#include <memory>
#include <string>

#include <BaseErrorListener.h>
#include <DefaultErrorStrategy.h>
#include <misc/IntervalSet.h>

#include "ance/core/Location.h"

namespace grammar
{
    class anceParser;
}

namespace ance::core
{
    class Reporter;
}

namespace ance::sources
{
    class SourceFile;
}

namespace ance::ast::parsing
{
    size_t getUtf32Length(std::string const& utf8);

    class ErrorHandler
    {
      public:
        explicit ErrorHandler(
            core::Reporter&            reporter,
            sources::SourceFile const* source_file,
            grammar::anceParser&       parser
        );

      private:
        class LexerErrorListener final : public antlr4::BaseErrorListener
        {
            [[noreturn]] void syntaxError(
                antlr4::Recognizer*,
                antlr4::Token*,
                size_t,
                size_t,
                std::string const& msg,
                std::exception_ptr
            ) override;
        };

        class ParserErrorListener final : public antlr4::BaseErrorListener
        {
          public:
            explicit ParserErrorListener(ErrorHandler& parent);

          private:
            [[nodiscard]] core::Location location(
                size_t line,
                size_t char_position
            ) const;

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
                size_t             line,
                size_t             char_position,
                std::string const& msg,
                std::exception_ptr
            ) override;

            [[nodiscard]] ErrorSite locateErrorSite(
                antlr4::Token* offending_symbol,
                size_t         line,
                size_t         char_position
            ) const;

            [[nodiscard]] bool reportIfUnexpectedCharacter(ErrorSite const& site) const;
            [[nodiscard]] bool reportIfUnexpectedEndOfFile(ErrorSite const& site) const;
            [[nodiscard]] bool reportIfExtraTopLevelStatement(
                ErrorSite const& site
            ) const;
            [[nodiscard]] bool reportIfMissingSemicolon(ErrorSite const& site) const;
            [[nodiscard]] bool reportIfClosingBracketMismatch(
                ErrorSite const& site
            ) const;
            [[nodiscard]] bool reportIfExpectedToken(ErrorSite const& site) const;
            [[nodiscard]] bool reportIfUnexpectedToken(ErrorSite const& site) const;

            ErrorHandler& parent_;
        };

        class ParserErrorStrategy final : public antlr4::DefaultErrorStrategy
        {
          public:
            void recover(antlr4::Parser* recognizer, std::exception_ptr error) override;

            void reportError(
                antlr4::Parser*                     recognizer,
                antlr4::RecognitionException const& error
            ) override;

            [[noreturn]] antlr4::Token* recoverInline(
                antlr4::Parser* recognizer
            ) override;

            void sync(antlr4::Parser* recognizer) override;

          private:
            static bool isOnlySemicolonMissingBeforeNextRule(antlr4::Parser* recognizer);

            bool is_follow_on_error_ = false;

            static bool isRecoveryPoint(antlr4::ParserRuleContext const* context);

            static bool isOpen(size_t type);

            static bool isClose(size_t type);
        };

      public:
        antlr4::BaseErrorListener* lexerErrorListener();

        antlr4::BaseErrorListener* parserErrorListener();

        std::shared_ptr<ParserErrorStrategy> parserErrorStrategy();

      private:
        LexerErrorListener  lexer_error_listener_;
        ParserErrorListener parser_error_listener_ {*this};

        std::shared_ptr<ParserErrorStrategy> parser_error_strategy_ =
            std::make_shared<ParserErrorStrategy>();

        core::Reporter&            reporter_;
        sources::SourceFile const* source_file_;
        grammar::anceParser&       parser_;
    };
}

#endif
