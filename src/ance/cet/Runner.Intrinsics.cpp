#include "ance/cet/Runner.Intrinsics.h"

#include <concepts>
#include <span>
#include <utility>

#include "ance/utility/Optional.h"
#include "ance/utility/TypeList.h"

#include "ance/core/Reporter.h"

#include "ance/sources/SourceTree.h"

#include "ance/bbt/Function.h"
#include "ance/bbt/Signature.h"
#include "ance/bbt/Type.h"

#include "ance/bbt/intrinsics/Declaration.h"
#include "ance/bbt/intrinsics/Intrinsics.h"

#include "ance/cet/Diagnostics.h"
#include "ance/cet/ValueExtensions.h"

namespace ance::cet::execution
{
    namespace
    {
        template<typename T>
        concept FloatValue = std::derived_from<T, bbt::Float>;
    }
}

struct ance::cet::execution::Intrinsics::Implementation
{
    Implementation(
        sources::SourceTree&                              source_tree,
        bbt::TypeContext&                                 type_context,
        std::function<void(std::filesystem::path const&)> include,
        std::function<bool(
            bbt::Signature const&,
            std::span<std::reference_wrapper<bbt::Type const> const>,
            std::span<core::Location const>,
            core::Location const&
        )>                                                expect_signature
    )
        : source_tree_(source_tree),
          type_context_(type_context),
          include_(std::move(include)),
          expect_signature_(std::move(expect_signature))
    {}

    struct Call
    {
        core::Location                         location;
        std::span<core::Location const>        argument_locations;
        std::reference_wrapper<core::Reporter> reporter;
    };

    Result<bbt::Value> run(
        bbt::intrinsics::Operation const                  intrinsic,
        utility::List<utility::Shared<bbt::Value const>>& arguments,
        std::span<core::Location const> const             argument_locations,
        core::Location const&                             location,
        core::Reporter&                                   reporter
    )
    {
        return intrinsic.visit([&]<typename Intrinsic>() {
            return runIntrinsic<Intrinsic>(
                arguments,
                argument_locations,
                location,
                reporter
            );
        });
    }

    template<bbt::intrinsics::Intrinsic Intrinsic>
    Result<bbt::Value> runIntrinsic(
        utility::List<utility::Shared<bbt::Value const>>& arguments,
        std::span<core::Location const> const             argument_locations,
        core::Location const&                             location,
        core::Reporter&                                   reporter
    )
    {
        utility::List<std::reference_wrapper<bbt::Type const>> argument_types;
        for (auto const& argument : arguments)
            argument_types.emplace_back(*argument->type());

        if (!expect_signature_(
                Intrinsic::signature(type_context_),
                argument_types,
                argument_locations,
                location
            ))
            return Abort {};

        utility::Optional<Call> const outer_call = call_;
        call_                                    = Call {
            .location           = location,
            .argument_locations = argument_locations,
            .reporter           = reporter
        };

        Result<typename Intrinsic::ReturnType> result = executeWithArguments<Intrinsic>(
            arguments,
            typename Intrinsic::ParameterList {},
            std::make_index_sequence<Intrinsic::ParameterList::size> {}
        );

        call_ = outer_call;

        return result;
    }

    template<bbt::intrinsics::ParameterDeclaration Parameter>
    static auto getArgument(
        utility::List<utility::Shared<bbt::Value const>> const& arguments,
        size_t const                                            index
    )
    {
        if constexpr (bbt::intrinsics::VariadicParameter<Parameter>)
            return std::span(arguments).subspan(index);
        else return arguments.at(index).as<typename Parameter::Type>();
    }

    template<
        bbt::intrinsics::Intrinsic Intrinsic,
        typename... Parameters,
        size_t... Indices>
    Result<typename Intrinsic::ReturnType> executeWithArguments(
        utility::List<utility::Shared<bbt::Value const>> const& arguments,
        utility::TypeList<Parameters...>,
        std::index_sequence<Indices...>
    )
    {
        return execute(Intrinsic {}, getArgument<Parameters>(arguments, Indices)...);
    }

    [[nodiscard]] Result<bbt::Unit> execute(bbt::intrinsics::NoOperation) const
    {
        // Do nothing.
        return bbt::Unit::make(type_context_);
    }

    [[nodiscard]] Result<VariableRef> execute(
        bbt::intrinsics::Declare,
        utility::Shared<ScopeRef const> const&        scope,
        utility::Shared<bbt::Identifier const> const& identifier,
        utility::Shared<bbt::Bool const> const&       is_variable,
        utility::Shared<bbt::Type const> const&       type
    ) const
    {
        auto variable = scope->value().declare(
            identifier->value(),
            type,
            is_variable->value(),
            call_->location,
            reporter()
        );

        if (!variable.hasValue()) return Abort {};

        return variable.value().as<VariableRef>();
    }

    [[nodiscard]] static Result<VariableRef> execute(
        bbt::intrinsics::Resolve,
        utility::Shared<ScopeRef const> const&        scope,
        utility::Shared<bbt::Identifier const> const& identifier
    )
    {
        auto [variable, status, reason] = scope->value().find(identifier->value());

        if (status != FindResult::Status::FOUND)
            return PendingResolution {
                .identifier = identifier->value(),
                .reason     = reason
            };

        return variable.value().as<VariableRef>();
    }

    [[nodiscard]] Result<bbt::Unit> execute(
        bbt::intrinsics::Erase,
        utility::Shared<ScopeRef const> const&        scope,
        utility::Shared<bbt::Identifier const> const& identifier
    ) const
    {
        switch (EraseResult const result = scope->value().erase(identifier->value());
                result)
        {
            case EraseResult::OK:
                return bbt::Unit::make(type_context_);

            case EraseResult::NOT_FOUND:
                return PendingResolution {
                    .identifier = identifier->value(),
                    .reason     = FindResult::NotFound {}
                };

            case EraseResult::IS_OUTER:
                reporter().error(
                    diagnostics::CannotEraseOuterName,
                    identifier->value().location()
                ) << "Erase of "
                  << identifier->value() << " which is declared in an outer scope";
                return Abort {};

            case EraseResult::IS_NOT_ORDERED:
                reporter().error(diagnostics::EraseInUnorderedScope, call_->location)
                    << "Erase in an unordered scope";
                return Abort {};
        }

        return Abort {};
    }

    [[nodiscard]] Result<ScopeRef> execute(
        bbt::intrinsics::GetParent,
        utility::Shared<ScopeRef const> const& scope
    ) const
    {
        if (scope->value().parent() == nullptr)
        {
            reporter().error(diagnostics::ScopeHasNoParent, call_->location)
                << "Scope has no parent";
            return Abort {};
        }

        return ScopeRef::make(*scope->value().parent(), type_context_);
    }

    [[nodiscard]] Result<bbt::Unit> execute(
        bbt::intrinsics::Log,
        utility::Shared<bbt::String const> const&   message,
        utility::Shared<bbt::Location const> const& location
    ) const
    {
        reporter().info(diagnostics::Log, location->value()) << message->value();

        return bbt::Unit::make(type_context_);
    }

    template<typename Converted>
    [[nodiscard]] Result<bbt::String> execute(
        bbt::intrinsics::ToString<Converted>,
        utility::Shared<Converted const> const& value
    ) const
    {
        return bbt::String::make(value->toString(), type_context_);
    }

    [[nodiscard]] Result<bbt::Bool> execute(
        bbt::intrinsics::Not<bbt::Bool>,
        utility::Shared<bbt::Bool const> const& operand
    ) const
    {
        return bbt::Bool::make(!operand->value(), type_context_);
    }

    [[nodiscard]] Result<bbt::Unit> execute(
        bbt::intrinsics::Include,
        utility::Shared<bbt::String const> const&   path,
        utility::Shared<bbt::Location const> const& base
    ) const
    {
        std::filesystem::path const file =
            source_tree_.getFile(base->value().fileIndex()).getDirectory()
            / path->value();

        include_(file);

        return bbt::Unit::make(type_context_);
    }

    [[nodiscard]] Result<bbt::Value> execute(
        bbt::intrinsics::CallIntrinsic,
        utility::Shared<bbt::String const> const&                name,
        std::span<utility::Shared<bbt::Value const> const> const arguments
    )
    {
        std::optional<bbt::intrinsics::Operation> target =
            bbt::intrinsics::Operation::fromString(name->value());
        if (!target.has_value())
        {
            reporter().error(diagnostics::UnknownIntrinsic, call_->location)
                << "Unknown intrinsic: '" << name->value() << "'";
            return Abort {};
        }

        utility::List<utility::Shared<bbt::Value const>> target_arguments(
            arguments.begin(),
            arguments.end()
        );

        return run(
            target.value(),
            target_arguments,
            call_->argument_locations.subspan(1),
            call_->location,
            reporter()
        );
    }

    [[nodiscard]] Result<bbt::Size> execute(
        bbt::intrinsics::Add<bbt::Size>,
        utility::Shared<bbt::Size const> const& left,
        utility::Shared<bbt::Size const> const& right
    ) const
    {
        return bbt::Size::make(left->value() + right->value(), type_context_);
    }

    [[nodiscard]] Result<bbt::Size> execute(
        bbt::intrinsics::Subtract<bbt::Size>,
        utility::Shared<bbt::Size const> const& left,
        utility::Shared<bbt::Size const> const& right
    ) const
    {
        return bbt::Size::make(left->value() - right->value(), type_context_);
    }

    [[nodiscard]] Result<bbt::Size> execute(
        bbt::intrinsics::Multiply<bbt::Size>,
        utility::Shared<bbt::Size const> const& left,
        utility::Shared<bbt::Size const> const& right
    ) const
    {
        return bbt::Size::make(left->value() * right->value(), type_context_);
    }

    [[nodiscard]] Result<bbt::Size> execute(
        bbt::intrinsics::Divide<bbt::Size>,
        utility::Shared<bbt::Size const> const& left,
        utility::Shared<bbt::Size const> const& right
    ) const
    {
        if (right->value() == 0)
        {
            reporter().error(diagnostics::DivisionByZero, call_->location)
                << "Division by zero";
            return Abort {};
        }

        return bbt::Size::make(left->value() / right->value(), type_context_);
    }

    [[nodiscard]] Result<bbt::Size> execute(
        bbt::intrinsics::Remainder<bbt::Size>,
        utility::Shared<bbt::Size const> const& left,
        utility::Shared<bbt::Size const> const& right
    ) const
    {
        if (right->value() == 0)
        {
            reporter().error(diagnostics::DivisionByZero, call_->location)
                << "Division by zero";
            return Abort {};
        }

        return bbt::Size::make(left->value() % right->value(), type_context_);
    }

    [[nodiscard]] Result<bbt::Size> execute(
        bbt::intrinsics::BitwiseNot<bbt::Size>,
        utility::Shared<bbt::Size const> const& operand
    ) const
    {
        return bbt::Size::make(~operand->value(), type_context_);
    }

    [[nodiscard]] Result<bbt::Bool> execute(
        bbt::intrinsics::LessThan<bbt::Size>,
        utility::Shared<bbt::Size const> const& left,
        utility::Shared<bbt::Size const> const& right
    ) const
    {
        return bbt::Bool::make(left->value() < right->value(), type_context_);
    }

    [[nodiscard]] Result<bbt::Bool> execute(
        bbt::intrinsics::LessThanOrEqual<bbt::Size>,
        utility::Shared<bbt::Size const> const& left,
        utility::Shared<bbt::Size const> const& right
    ) const
    {
        return bbt::Bool::make(left->value() <= right->value(), type_context_);
    }

    [[nodiscard]] Result<bbt::Bool> execute(
        bbt::intrinsics::GreaterThan<bbt::Size>,
        utility::Shared<bbt::Size const> const& left,
        utility::Shared<bbt::Size const> const& right
    ) const
    {
        return bbt::Bool::make(left->value() > right->value(), type_context_);
    }

    [[nodiscard]] Result<bbt::Bool> execute(
        bbt::intrinsics::GreaterThanOrEqual<bbt::Size>,
        utility::Shared<bbt::Size const> const& left,
        utility::Shared<bbt::Size const> const& right
    ) const
    {
        return bbt::Bool::make(left->value() >= right->value(), type_context_);
    }

    template<FloatValue Operand>
    [[nodiscard]] Result<Operand> execute(
        bbt::intrinsics::Add<Operand>,
        utility::Shared<Operand const> const& left,
        utility::Shared<Operand const> const& right
    ) const
    {
        llvm::APFloat result = left->value();
        result.add(right->value(), llvm::APFloat::rmNearestTiesToEven);
        return Operand::make(std::move(result), type_context_);
    }

    template<FloatValue Operand>
    [[nodiscard]] Result<Operand> execute(
        bbt::intrinsics::Subtract<Operand>,
        utility::Shared<Operand const> const& left,
        utility::Shared<Operand const> const& right
    ) const
    {
        llvm::APFloat result = left->value();
        result.subtract(right->value(), llvm::APFloat::rmNearestTiesToEven);
        return Operand::make(std::move(result), type_context_);
    }

    template<FloatValue Operand>
    [[nodiscard]] Result<Operand> execute(
        bbt::intrinsics::Multiply<Operand>,
        utility::Shared<Operand const> const& left,
        utility::Shared<Operand const> const& right
    ) const
    {
        llvm::APFloat result = left->value();
        result.multiply(right->value(), llvm::APFloat::rmNearestTiesToEven);
        return Operand::make(std::move(result), type_context_);
    }

    template<FloatValue Operand>
    [[nodiscard]] Result<Operand> execute(
        bbt::intrinsics::Divide<Operand>,
        utility::Shared<Operand const> const& left,
        utility::Shared<Operand const> const& right
    ) const
    {
        llvm::APFloat result = left->value();
        result.divide(right->value(), llvm::APFloat::rmNearestTiesToEven);
        return Operand::make(std::move(result), type_context_);
    }

    template<FloatValue Operand>
    [[nodiscard]] Result<Operand> execute(
        bbt::intrinsics::Remainder<Operand>,
        utility::Shared<Operand const> const& left,
        utility::Shared<Operand const> const& right
    ) const
    {
        llvm::APFloat result = left->value();
        result.remainder(right->value());
        return Operand::make(std::move(result), type_context_);
    }

    template<FloatValue Operand>
    [[nodiscard]] Result<Operand> execute(
        bbt::intrinsics::Negate<Operand>,
        utility::Shared<Operand const> const& operand
    ) const
    {
        llvm::APFloat result = operand->value();
        result.changeSign();
        return Operand::make(std::move(result), type_context_);
    }

    template<FloatValue Operand>
    [[nodiscard]] Result<bbt::Bool> execute(
        bbt::intrinsics::LessThan<Operand>,
        utility::Shared<Operand const> const& left,
        utility::Shared<Operand const> const& right
    ) const
    {
        llvm::APFloat::cmpResult const comparison = left->value().compare(right->value());
        return bbt::Bool::make(comparison == llvm::APFloat::cmpLessThan, type_context_);
    }

    template<FloatValue Operand>
    [[nodiscard]] Result<bbt::Bool> execute(
        bbt::intrinsics::LessThanOrEqual<Operand>,
        utility::Shared<Operand const> const& left,
        utility::Shared<Operand const> const& right
    ) const
    {
        llvm::APFloat::cmpResult const comparison = left->value().compare(right->value());
        return bbt::Bool::make(
            comparison == llvm::APFloat::cmpLessThan
                || comparison == llvm::APFloat::cmpEqual,
            type_context_
        );
    }

    template<FloatValue Operand>
    [[nodiscard]] Result<bbt::Bool> execute(
        bbt::intrinsics::GreaterThan<Operand>,
        utility::Shared<Operand const> const& left,
        utility::Shared<Operand const> const& right
    ) const
    {
        llvm::APFloat::cmpResult const comparison = left->value().compare(right->value());
        return bbt::Bool::make(
            comparison == llvm::APFloat::cmpGreaterThan,
            type_context_
        );
    }

    template<FloatValue Operand>
    [[nodiscard]] Result<bbt::Bool> execute(
        bbt::intrinsics::GreaterThanOrEqual<Operand>,
        utility::Shared<Operand const> const& left,
        utility::Shared<Operand const> const& right
    ) const
    {
        llvm::APFloat::cmpResult const comparison = left->value().compare(right->value());
        return bbt::Bool::make(
            comparison == llvm::APFloat::cmpGreaterThan
                || comparison == llvm::APFloat::cmpEqual,
            type_context_
        );
    }

    template<FloatValue Operand>
    [[nodiscard]] Result<bbt::Bool> execute(
        bbt::intrinsics::Equal<Operand>,
        utility::Shared<Operand const> const& left,
        utility::Shared<Operand const> const& right
    ) const
    {
        llvm::APFloat::cmpResult const comparison = left->value().compare(right->value());
        return bbt::Bool::make(comparison == llvm::APFloat::cmpEqual, type_context_);
    }

    template<FloatValue Operand>
    [[nodiscard]] Result<bbt::Bool> execute(
        bbt::intrinsics::NotEqual<Operand>,
        utility::Shared<Operand const> const& left,
        utility::Shared<Operand const> const& right
    ) const
    {
        llvm::APFloat::cmpResult const comparison = left->value().compare(right->value());
        return bbt::Bool::make(comparison != llvm::APFloat::cmpEqual, type_context_);
    }

    template<typename Operand>
    [[nodiscard]] Result<bbt::Bool> execute(
        bbt::intrinsics::Equal<Operand>,
        utility::Shared<Operand const> const& left,
        utility::Shared<Operand const> const& right
    ) const
    {
        return bbt::Bool::make(left->equals(*right), type_context_);
    }

    template<typename Operand>
    [[nodiscard]] Result<bbt::Bool> execute(
        bbt::intrinsics::NotEqual<Operand>,
        utility::Shared<Operand const> const& left,
        utility::Shared<Operand const> const& right
    ) const
    {
        return bbt::Bool::make(!left->equals(*right), type_context_);
    }

    [[nodiscard]] core::Reporter& reporter() const
    {
        return call_->reporter;
    }

    sources::SourceTree& source_tree_;
    bbt::TypeContext&    type_context_;

    std::function<void(std::filesystem::path const&)> include_;
    std::function<bool(
        bbt::Signature const&,
        std::span<std::reference_wrapper<bbt::Type const> const>,
        std::span<core::Location const>,
        core::Location const&
    )>
        expect_signature_;

    utility::Optional<Call> call_ = std::nullopt;
};

ance::cet::execution::Intrinsics::Intrinsics(
    sources::SourceTree&                              source_tree,
    bbt::TypeContext&                                 type_context,
    std::function<void(std::filesystem::path const&)> include,
    std::function<bool(
        bbt::Signature const&,
        std::span<std::reference_wrapper<bbt::Type const> const>,
        std::span<core::Location const>,
        core::Location const&
    )>                                                expect_signature
)
    : implementation_(
          utility::makeOwned<Implementation>(
              source_tree,
              type_context,
              std::move(include),
              std::move(expect_signature)
          )
      )
{}

ance::cet::execution::Intrinsics::~Intrinsics() = default;

ance::cet::execution::Result<ance::bbt::Value> ance::cet::execution::Intrinsics::run(
    bbt::intrinsics::Operation const                  intrinsic,
    utility::List<utility::Shared<bbt::Value const>>& arguments,
    std::span<core::Location const> const             argument_locations,
    core::Location const&                             location,
    core::Reporter&                                   reporter
)
{
    return implementation_
        ->run(intrinsic, arguments, argument_locations, location, reporter);
}
