#ifndef ANCE_RST_DIAGNOSTICS_H
#define ANCE_RST_DIAGNOSTICS_H

#include "ance/core/Diagnostic.h"

/// Diagnostic definitions emitted by the RST compiler stage.
namespace ance::rst::diagnostics
{
    inline constexpr core::DiagnosticDefinition RedundantUnitReturn {
        "redundant-unit-return"
    };
    inline constexpr core::DiagnosticDefinition ReduceNode {"reduce-node"};
    inline constexpr core::DiagnosticDefinition ReduceFileEnter {"reduce-file-enter"};
    inline constexpr core::DiagnosticDefinition ReduceFileExit {"reduce-file-exit"};
    inline constexpr core::DiagnosticDefinition ReduceDeclarationEnter {
        "reduce-declaration-enter"
    };
    inline constexpr core::DiagnosticDefinition ReduceDeclarationExit {
        "reduce-declaration-exit"
    };
}

#endif
