#ifndef ANCE_EST_DIAGNOSTICS_H
#define ANCE_EST_DIAGNOSTICS_H

#include "ance/core/Diagnostic.h"

/// Diagnostic definitions emitted by the EST compiler stage.
namespace ance::est::diagnostics
{
    inline constexpr core::DiagnosticDefinition RedundantUnitReturn {
        "redundant-unit-return"
    };
    inline constexpr core::DiagnosticDefinition ExpandNode {"expand-node"};
    inline constexpr core::DiagnosticDefinition ExpandFileEnter {"expand-file-enter"};
    inline constexpr core::DiagnosticDefinition ExpandFileExit {"expand-file-exit"};
    inline constexpr core::DiagnosticDefinition ExpandDeclarationEnter {
        "expand-declaration-enter"
    };
    inline constexpr core::DiagnosticDefinition ExpandDeclarationExit {
        "expand-declaration-exit"
    };
}

#endif
