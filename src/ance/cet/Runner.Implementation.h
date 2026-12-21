#ifndef ANCE_CET_RUNNER_IMPLEMENTATION_H
#define ANCE_CET_RUNNER_IMPLEMENTATION_H

#include <filesystem>
#include <functional>
#include <list>
#include <span>
#include <string>
#include <tuple>

#include "ance/utility/Optional.h"
#include "ance/utility/Owners.h"

#include "ance/core/Reporter.h"
#include "ance/core/TraceSummary.h"

#include "ance/bbt/Node.h"
#include "ance/bbt/Signature.h"
#include "ance/bbt/Type.h"

#include "ance/cet/Runner.Intrinsics.h"
#include "ance/cet/Scope.h"
#include "ance/cet/Temporary.h"
#include "ance/cet/ValueExtensions.h"

namespace ance::cet
{
    class Memory;
}

namespace ance::cet::execution
{
    /// The context for summarizing BBT nodes while running them.
    struct RunnerTraceContext
    {
        Scope& scope;

        /// Shows a temporary with its current value and type, or only its ID if it does not exist in the scope.
        [[nodiscard]] core::TraceSummary summarizeBriefly(
            bbt::Temporary const& temporary
        ) const;
    };

    enum class ExecutionResult
    {
        /// The run point has completed execution. Only produced by top-level run points.
        Completed,
        /// The run point is pending on the resolution of a name. Running it directly again will again result in pending.
        Pending,
        /// The run point yielded execution to allow re-entry into itself, e.g. after the function changed. It should be entered again immediately.
        Yield,
        /// The run point encountered an unrecoverable error.
        Error,
    };

    std::ostream& operator<<(std::ostream& os, ExecutionResult result);

    struct RunPoint
    {
        RunPoint(
            utility::Shared<bbt::Flow const>                           executed_flow,
            utility::Optional<utility::Shared<bbt::Type const>> const& type,
            Scope*                                                     initial_scope
        );

        utility::Shared<bbt::Flow const> flow;

        utility::Optional<utility::Shared<bbt::Type const>> return_type;

        bbt::BasicBlock const* block           = nullptr;
        size_t                 statement_index = 0;
        Scope*                 scope           = nullptr;

        utility::Optional<utility::Shared<bbt::Value const>> return_value = std::nullopt;

        RunPoint& getExecutableRunPoint();

        [[nodiscard]] RunPoint const& getExecutableRunPoint() const;

        [[nodiscard]] bool isTopLevel() const;

        [[nodiscard]] bool isExecuting() const;

        void enter();

        void exit();

        void popLevel(utility::Shared<bbt::Value const> lower_return_value);

        void pushLevel(
            utility::Shared<bbt::Flow const> executed_flow,
            utility::Optional<utility::Shared<bbt::Type const>> const&
                   expected_return_type,
            Scope& initial_scope
        ) const;

        [[nodiscard]] utility::Optional<PendingResolution> const& getBlocker() const;

        void setBlocker(PendingResolution const& blocker);

      private:
        [[nodiscard]] std::list<RunPoint>& stack() const;

        // todo: the self-referential nature of this is ugly, split into two types

        std::list<RunPoint>  stack_;
        std::list<RunPoint>* target_stack_ = &stack_;

        utility::Optional<PendingResolution> blocker_   = std::nullopt;
        bool                                 executing_ = false;
    };

    struct State
    {
        RunPoint* current_run_point       = nullptr;
        size_t    current_statement_index = 0;
        Scope*    current_scope           = nullptr;

        bbt::BasicBlock const* next = nullptr;

        utility::Optional<utility::Shared<bbt::Value const>> return_value = std::nullopt;
        utility::Optional<ExecutionResult> execution_result               = std::nullopt;

        State() = default;

        State(
            Scope*                 scope,
            RunPoint*              run_point,
            size_t                 statement_index,
            bbt::BasicBlock const* next_block
        );
    };

    class BBT final : public bbt::Visitor<>
    {
      public:
        using Visitor::visit;

        BBT(sources::SourceTree&                                           source_tree,
            core::Reporter&                                                reporter,
            bbt::TypeContext&                                              type_context,
            std::function<utility::Optional<
                utility::Owned<bbt::Flows>>(std::filesystem::path const&)> get_flows);

        ~BBT() override = default;

        void schedule(
            utility::Shared<bbt::Flow const> flow,
            utility::Optional<utility::Shared<bbt::Type const>> const&
                   expected_return_type,
            Scope* scope
        );

        void scheduleCore(utility::Owned<bbt::Flow> flow);

        [[nodiscard]] bool hasExecutableRunPoints() const;

        std::list<RunPoint>::iterator getRunPointBegin();

        std::list<RunPoint>::iterator getRunPointEnd();

        std::list<RunPoint>::iterator removeRunPoint(
            std::list<RunPoint>::iterator const& index
        );

        void reportBlockers() const;

        std::tuple<ExecutionResult, utility::Shared<bbt::Value const>> execute(
            RunPoint* run_point
        );

        ExecutionResult execute(RunPoint& run_point);

        [[nodiscard]] bool expectType(
            bbt::Type const&      expected,
            bbt::Type const&      actual,
            core::Location const& location
        ) const;

        [[nodiscard]] bool expectSignature(
            bbt::Signature const&                                          signature,
            std::span<std::reference_wrapper<bbt::Type const> const> const argument_types,
            std::span<core::Location const> const argument_locations,
            core::Location const&                 location
        ) const;

        /// Given a value, give a dereferenced value.
        /// If the value is a reference, the referenced value is accessed repeatedly until it is not a reference.
        /// If the value is not a reference, it is returned directly.
        [[nodiscard]] static utility::Shared<bbt::Value const> deReference(
            utility::Shared<bbt::Value const> value
        );

        /// The semantics match that of \c deReference , returning the type the method would return given the type of the passed in value.
        /// Essentially, it strips all reference parts around a type.
        [[nodiscard]] static bbt::Type const& deReferenceType(bbt::Type const& type);

        /// Dereference and cast a value in one step.
        template<typename T>
        static T const& deReference(utility::Shared<bbt::Value const> value)
        {
            return deReference(value)->as<T>();
        }

        /// Get a memory location as a reference.
        /// If the memory location already stores a reference, that is returned.
        /// If not, a reference to the memory location is created.
        static utility::Shared<Reference const> asReference(Memory& memory);

        static utility::Optional<utility::Shared<bbt::Type const>> getCommonType(
            std::span<utility::Shared<bbt::Type const>> types
        );

        bool expectCommonType(
            std::span<utility::Shared<bbt::Type const>>          types,
            utility::Optional<utility::Shared<bbt::Type const>>* common_type,
            core::Location const&                                location
        ) const;

        void abort();

        void block(PendingResolution const& blocker);

        void yield();

        [[nodiscard]] Scope& scope();

        void declareCoreVariable(
            core::Identifier const&           name,
            utility::Shared<bbt::Value const> value
        );

        utility::Shared<bbt::Value const> getCoreVariableValue(
            core::Identifier const& name
        );

        [[nodiscard]] RunnerTraceContext traceContext();

        /// Describes the current execution position.
        [[nodiscard]] std::string tracePosition(bool include_statement_index) const;

      protected:
        using Visitor::doVisit;

        void preVisit(bbt::Statement const& statement) override;
        void postVisit(bbt::Statement const& statement) override;
        void preVisit(bbt::Link const& link) override;
        void postVisit(bbt::Link const& link) override;

        void doVisit(bbt::Flows const&) override;
        void doVisit(bbt::UnorderedScope const&) override;
        void doVisit(bbt::Flow const&) override;
        void doVisit(bbt::BasicBlock const& basic_block) override;

        void doVisit(bbt::ErrorLink const& error_link) override;
        void doVisit(bbt::Return const& return_link) override;
        void doVisit(bbt::Branch const& branch_link) override;
        void doVisit(bbt::Jump const& jump_link) override;
        void doVisit(bbt::Switch const& switch_link) override;

        void doVisit(bbt::SwitchCase const&) override;
        void doVisit(bbt::Parameter const&) override;

        void doVisit(bbt::ErrorStatement const& error_statement) override;
        void doVisit(bbt::Assert const& assert_statement) override;
        void doVisit(bbt::Store const& store) override;
        void doVisit(bbt::Access const& access) override;
        void doVisit(bbt::Temporary const& temporary) override;
        void doVisit(bbt::Dereference const& dereference) override;
        void doVisit(bbt::Intrinsic const& intrinsic) override;
        void doVisit(bbt::Call const& call) override;
        void doVisit(bbt::Subscript const& subscript) override;
        void doVisit(bbt::FunctionConstructor const& function_constructor) override;
        void doVisit(bbt::Constant const& constant) override;
        void doVisit(bbt::Default const& default_value) override;
        void doVisit(bbt::CurrentScope const& current_scope) override;
        void doVisit(
            bbt::GetUnaryOperatorFunctionIdentifier const&
                get_unary_operator_function_identifier
        ) override;
        void doVisit(
            bbt::GetBinaryOperatorFunctionIdentifier const&
                get_binary_operator_function_identifier
        ) override;
        void doVisit(bbt::TypeOf const& type_of) override;
        void doVisit(bbt::ArrayTypeConstructor const& array_type) override;
        void doVisit(bbt::ArrayConstructor const& array_constructor) override;
        void doVisit(bbt::OrderedScopeEnter const& scope_enter) override;
        void doVisit(bbt::OrderedScopeExit const& scope_exit) override;
        void doVisit(bbt::SetReturnValue const& set_return_value) override;

      private:
        sources::SourceTree& source_tree_;
        core::Reporter&      reporter_;
        bbt::TypeContext&    type_context_;
        std::function<
            utility::Optional<utility::Owned<bbt::Flows>>(std::filesystem::path const&)>
            read_flows_;

        void scheduleFlows(utility::Shared<bbt::Flows const> const& flows);

        std::function<void(std::filesystem::path const&)> include_;

        Intrinsics intrinsics_;

        std::list<RunPoint>                             run_points_      = {};
        utility::List<utility::Shared<bbt::Flow const>> scheduled_flows_ = {};

        utility::Owned<CoreScope> core_language_scope_;
        Scope&                    project_scope_;

        State state_;
    };
}

#endif
