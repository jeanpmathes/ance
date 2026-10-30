#ifndef ANCE_BBT_DIAGNOSTICS_H
#define ANCE_BBT_DIAGNOSTICS_H

#include "ance/core/Diagnostic.h"

/// Diagnostic definitions emitted by the BBT compiler stage.
namespace ance::bbt::diagnostics
{
    inline constexpr core::DiagnosticDefinition UnreachableCode {"unreachable-code"};
    inline constexpr core::DiagnosticDefinition BreakOutsideLoop {"break-outside-loop"};
    inline constexpr core::DiagnosticDefinition ContinueOutsideLoop {
        "continue-outside-loop"
    };
    inline constexpr core::DiagnosticDefinition ReturnOutsideFunction {
        "return-outside-function"
    };
    inline constexpr core::DiagnosticDefinition SegmentFlowEnter {"segment-flow-enter"};
    inline constexpr core::DiagnosticDefinition SegmentCreateBlock {
        "segment-create-block"
    };
    inline constexpr core::DiagnosticDefinition SegmentCreateLink {"segment-create-link"};
    inline constexpr core::DiagnosticDefinition SegmentFlowExit {"segment-flow-exit"};
    inline constexpr core::DiagnosticDefinition SegmentSimplifyEnter {
        "segment-simplify-enter"
    };
    inline constexpr core::DiagnosticDefinition SegmentSimplifyExit {
        "segment-simplify-exit"
    };
    inline constexpr core::DiagnosticDefinition SegmentOrderedFileEnter {
        "segment-ordered-file-enter"
    };
    inline constexpr core::DiagnosticDefinition SegmentOrderedFileExit {
        "segment-ordered-file-exit"
    };
    inline constexpr core::DiagnosticDefinition SegmentUnorderedFileEnter {
        "segment-unordered-file-enter"
    };
    inline constexpr core::DiagnosticDefinition SegmentUnorderedFileExit {
        "segment-unordered-file-exit"
    };
    inline constexpr core::DiagnosticDefinition SegmentDeclarationEnter {
        "segment-declaration-enter"
    };
    inline constexpr core::DiagnosticDefinition SegmentDeclarationExit {
        "segment-declaration-exit"
    };
    inline constexpr core::DiagnosticDefinition SegmentVisitDeclaration {
        "segment-visit-declaration"
    };
    inline constexpr core::DiagnosticDefinition SegmentVisitStatement {
        "segment-visit-statement"
    };
    inline constexpr core::DiagnosticDefinition SegmentVisitExpression {
        "segment-visit-expression"
    };
}

#endif
