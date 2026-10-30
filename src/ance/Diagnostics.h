#ifndef ANCE_DIAGNOSTICS_H
#define ANCE_DIAGNOSTICS_H

#include "ance/core/Diagnostic.h"

/// Diagnostic definitions emitted by command-line handling.
namespace ance::diagnostics
{
    inline constexpr core::DiagnosticDefinition UnknownCliOption {"unknown-cli-option"};
    inline constexpr core::DiagnosticDefinition MultipleInputFiles {
        "multiple-input-files"
    };
    inline constexpr core::DiagnosticDefinition MissingInputFile {"missing-input-file"};
    inline constexpr core::DiagnosticDefinition InputFileDoesNotExist {
        "input-file-does-not-exist"
    };
    inline constexpr core::DiagnosticDefinition InternalCompilerError {
        "internal-compiler-error"
    };
}

#endif
