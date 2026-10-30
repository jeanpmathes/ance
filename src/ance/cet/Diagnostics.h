#ifndef ANCE_CET_DIAGNOSTICS_H
#define ANCE_CET_DIAGNOSTICS_H

#include "ance/core/Diagnostic.h"

/// Diagnostic definitions emitted by the CET compiler stage.
namespace ance::cet::diagnostics
{
    inline constexpr core::DiagnosticDefinition UnresolvedName {"unresolved-name"};
    inline constexpr core::DiagnosticDefinition UnexpectedType {"unexpected-type"};
    inline constexpr core::DiagnosticDefinition TooFewArguments {"too-few-arguments"};
    inline constexpr core::DiagnosticDefinition WrongArgumentCount {
        "wrong-argument-count"
    };
    inline constexpr core::DiagnosticDefinition NoCommonType {"no-common-type"};
    inline constexpr core::DiagnosticDefinition CannotRunLink {"cannot-run-link"};
    inline constexpr core::DiagnosticDefinition IncompleteMatch {"incomplete-match"};
    inline constexpr core::DiagnosticDefinition UnreachablePattern {
        "unreachable-pattern"
    };
    inline constexpr core::DiagnosticDefinition CannotRunStatement {
        "cannot-run-statement"
    };
    inline constexpr core::DiagnosticDefinition AssertionFailed {"assertion-failed"};
    inline constexpr core::DiagnosticDefinition StoreToNonVariable {
        "store-to-non-variable"
    };
    inline constexpr core::DiagnosticDefinition TypeNotSubscriptable {
        "type-not-subscriptable"
    };
    inline constexpr core::DiagnosticDefinition SubscriptOutOfBounds {
        "subscript-out-of-bounds"
    };
    inline constexpr core::DiagnosticDefinition ParameterHidesParameter {
        "parameter-hides-parameter"
    };
    inline constexpr core::DiagnosticDefinition MissingReturnValue {
        "missing-return-value"
    };
    inline constexpr core::DiagnosticDefinition NoDefaultValue {"no-default-value"};
    inline constexpr core::DiagnosticDefinition UndefinedUnaryOperator {
        "undefined-unary-operator"
    };
    inline constexpr core::DiagnosticDefinition UndefinedBinaryOperator {
        "undefined-binary-operator"
    };
    inline constexpr core::DiagnosticDefinition UntypedEmptyArray {"untyped-empty-array"};
    inline constexpr core::DiagnosticDefinition RunnerScheduleFlow {
        "runner-schedule-flow"
    };
    inline constexpr core::DiagnosticDefinition RunnerRunPointEnter {
        "runner-run-point-enter"
    };
    inline constexpr core::DiagnosticDefinition RunnerRunPointExit {
        "runner-run-point-exit"
    };
    inline constexpr core::DiagnosticDefinition RunnerAbort {"runner-abort"};
    inline constexpr core::DiagnosticDefinition RunnerBlock {"runner-block"};
    inline constexpr core::DiagnosticDefinition RunnerYield {"runner-yield"};
    inline constexpr core::DiagnosticDefinition RunnerRunEnter {"runner-run-enter"};
    inline constexpr core::DiagnosticDefinition RunnerRunExitError {
        "runner-run-exit-error"
    };
    inline constexpr core::DiagnosticDefinition RunnerRunExitBlocked {
        "runner-run-exit-blocked"
    };
    inline constexpr core::DiagnosticDefinition RunnerRunExitComplete {
        "runner-run-exit-complete"
    };
    inline constexpr core::DiagnosticDefinition RunnerProjectEnter {
        "runner-project-enter"
    };
    inline constexpr core::DiagnosticDefinition RunnerProjectExitNoSegment {
        "runner-project-exit-no-segment"
    };
    inline constexpr core::DiagnosticDefinition RunnerProjectExitFailRun {
        "runner-project-exit-fail-run"
    };
    inline constexpr core::DiagnosticDefinition RunnerProjectExitFailValidate {
        "runner-project-exit-fail-validate"
    };
    inline constexpr core::DiagnosticDefinition RunnerCoreEnter {"runner-core-enter"};
    inline constexpr core::DiagnosticDefinition RunnerCoreExitNoSegment {
        "runner-core-exit-no-segment"
    };
    inline constexpr core::DiagnosticDefinition RunnerCoreExitOk {"runner-core-exit-ok"};
    inline constexpr core::DiagnosticDefinition RunLink {"run-link"};
    inline constexpr core::DiagnosticDefinition RunStatement {"run-statement"};
    inline constexpr core::DiagnosticDefinition CannotEraseOuterName {
        "cannot-erase-outer-name"
    };
    inline constexpr core::DiagnosticDefinition EraseInUnorderedScope {
        "erase-in-unordered-scope"
    };
    inline constexpr core::DiagnosticDefinition ScopeHasNoParent {"scope-has-no-parent"};
    inline constexpr core::DiagnosticDefinition Log {"log"};
    inline constexpr core::DiagnosticDefinition UnknownIntrinsic {"unknown-intrinsic"};
    inline constexpr core::DiagnosticDefinition DivisionByZero {"division-by-zero"};
    inline constexpr core::DiagnosticDefinition LateShadowing {"late-shadowing"};
    inline constexpr core::DiagnosticDefinition NameAlreadyDefined {
        "name-already-defined"
    };
}

#endif
