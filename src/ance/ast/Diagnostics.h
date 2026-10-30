#ifndef ANCE_AST_DIAGNOSTICS_H
#define ANCE_AST_DIAGNOSTICS_H

#include "ance/core/Diagnostic.h"

/// Diagnostic definitions emitted by the AST compiler stage.
namespace ance::ast::diagnostics
{
    inline constexpr core::DiagnosticDefinition UnexpectedCharacter {
        "unexpected-character"
    };
    inline constexpr core::DiagnosticDefinition UnexpectedEndOfFile {
        "unexpected-end-of-file"
    };
    inline constexpr core::DiagnosticDefinition ExtraTopLevelStatement {
        "extra-top-level-statement"
    };
    inline constexpr core::DiagnosticDefinition MissingSemicolon {"missing-semicolon"};
    inline constexpr core::DiagnosticDefinition ClosingBracketMismatch {
        "closing-bracket-mismatch"
    };
    inline constexpr core::DiagnosticDefinition ExpectedToken {"expected-token"};
    inline constexpr core::DiagnosticDefinition UnexpectedToken {"unexpected-token"};
    inline constexpr core::DiagnosticDefinition UnsupportedFeature {
        "unsupported-feature"
    };
    inline constexpr core::DiagnosticDefinition UninitializedConstant {
        "uninitialized-constant"
    };
    inline constexpr core::DiagnosticDefinition FileReadFailed {"file-read-failed"};
    inline constexpr core::DiagnosticDefinition ParseNode {"parse-node"};
    inline constexpr core::DiagnosticDefinition ParseEnter {"parse-enter"};
    inline constexpr core::DiagnosticDefinition ParseExit {"parse-exit"};
}

#endif
