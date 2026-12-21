#include "ance/cet/Runner.Implementation.h"

#include <functional>
#include <map>
#include <ranges>
#include <utility>

#include "ance/bbt/Function.h"
#include "ance/bbt/IntrinsicSignature.h"

#include "ance/cet/Diagnostics.h"
#include "ance/cet/Variable.h"

namespace ance::cet::execution
{
    void BBT::doVisit(bbt::ErrorStatement const& error_statement)
    {
        reporter_.error(diagnostics::CannotRunStatement, error_statement.location)
            << "Cannot execute this statement";

        abort();
    }

    void BBT::doVisit(bbt::Assert const& assert_statement)
    {
        // todo: assert can be replaced with a function when compiletime exec is good enough
        // todo: in compiletime, it would use an advanced version of the log intrinsic, maybe in combination with a fail intrinsic
        // todo: in runtime, it would call the corresponding function of the language runtime, using a runtime_library_call intrinsic
        // todo: to select the right variant, one could have overloads that just differ in execution mode

        utility::Shared<bbt::Value const> condition =
            deReference(scope().getTemporary(assert_statement.condition).read());
        if (!expectType(
                *type_context_.Bool(),
                *condition->type(),
                assert_statement.condition.location
            ))
        {
            abort();
            return;
        }

        if (!deReference<bbt::Bool>(condition).value())
        {
            reporter_.error(diagnostics::AssertionFailed, assert_statement.location)
                << "Assertion failed";
            abort();
        }
    }

    void BBT::doVisit(bbt::Store const& store)
    {
        utility::Shared<bbt::Value const> target =
            scope().getTemporary(store.target).read();
        utility::Shared<bbt::Value const> value =
            scope().getTemporary(store.value).read();

        if (!target->type()->isReference() || !target->type()->variability().isVariable())
        {
            reporter_.error(diagnostics::StoreToNonVariable, store.target.location)
                << "Store to a value that is not a variable reference";
            abort();
            return;
        }

        // todo: this is not ideal with constants, technically we could get a ref to it when it is not defined yet but then write twice to it through the same ref

        utility::Shared<Reference const> reference = target.as<Reference>();

        if (!expectType(
                *target->type()->getConstructingType(0),
                *value->type(),
                store.value.location
            ))
        {
            abort();
            return;
        }

        reference->address().write(deReference(value));
    }

    void BBT::doVisit(bbt::Access const& access)
    {
        utility::Shared<bbt::Value const> target =
            deReference(scope().getTemporary(access.variable).read());

        if (!expectType(
                *type_context_.VariableRef(),
                *target->type(),
                access.variable.location
            ))
        {
            abort();
            return;
        }

        Variable& variable = target->as<VariableRef>().value();

        // todo: using type inference, we could determine whether we want to later write to it or if not, if yes and final we could output an error here
        // todo: we could also check whether it is already defined if we want to read later, catching reads from undefined variables

        // todo: right now, reading from this ref would be possible even if the variable is not defined

        scope().getTemporary(access.destination).write(variable.access());
    }

    void BBT::doVisit(bbt::Temporary const& temporary)
    {
        scope().createTemporary(temporary);
    }

    void BBT::doVisit(bbt::Dereference const& dereference)
    {
        utility::Shared<bbt::Value const> const value =
            scope().getTemporary(dereference.target).read();
        scope().getTemporary(dereference.destination).write(deReference(value));
    }

    void BBT::doVisit(bbt::Intrinsic const& intrinsic)
    {
        auto [signature, _] =
            bbt::getIntrinsicSignature(intrinsic.intrinsic, type_context_);

        utility::List<std::reference_wrapper<bbt::Type const>> argument_types     = {};
        utility::List<core::Location>                          argument_locations = {};

        for (auto argument : intrinsic.arguments)
        {
            utility::Shared<bbt::Value const> value =
                scope().getTemporary(argument.get()).read();
            argument_types.emplace_back(*value->type());
            argument_locations.emplace_back(argument.get().location);
        }

        if (!expectSignature(
                signature,
                argument_types,
                argument_locations,
                intrinsic.location
            ))
        {
            abort();
            return;
        }

        utility::List<utility::Shared<bbt::Value const>> arguments = {};

        for (auto argument : intrinsic.arguments)
        {
            utility::Shared<bbt::Value const> value =
                scope().getTemporary(argument.get()).read();
            arguments.emplace_back(deReference(value));
        }

        auto result = intrinsics_.run(intrinsic.intrinsic, arguments, intrinsic.location);

        if (result.isFailed())
        {
            abort();
        }
        else if (result.isPending())
        {
            block(result.getPending());
        }
        else
        {
            scope()
                .getTemporary(intrinsic.destination)
                .write(deReference(result.getResult()));
        }
    }

    void BBT::doVisit(bbt::Call const& call)
    {
        RunPoint& run_point = *state_.current_run_point;

        if (run_point.return_value.hasValue())
        {
            scope()
                .getTemporary(call.destination)
                .write(deReference(run_point.return_value.value()));

            run_point.return_value = std::nullopt;

            return;
        }

        utility::Shared<bbt::Value const> called =
            deReference(scope().getTemporary(call.called).read());

        if (!expectType(*type_context_.Function(), *called->type(), call.called.location))
        {
            abort();
            return;
        }

        utility::Shared<bbt::Function const> function  = called.as<bbt::Function>();
        bbt::Signature                       signature = function->signature();

        utility::List<std::reference_wrapper<bbt::Type const>> argument_types     = {};
        utility::List<core::Location>                          argument_locations = {};

        for (auto argument : call.arguments)
        {
            utility::Shared<bbt::Value const> value =
                scope().getTemporary(argument.get()).read();
            argument_types.emplace_back(*value->type());
            argument_locations.emplace_back(argument.get().location);
        }

        if (!expectSignature(
                signature,
                argument_types,
                argument_locations,
                call.location
            ))
        {
            abort();
            return;
        }

        utility::List<utility::Shared<bbt::Value const>> arguments = {};
        for (auto argument : call.arguments)
        {
            arguments.emplace_back(scope().getTemporary(argument.get()).read());
        }

        Scope& function_scope = project_scope_.addChildScope(
            utility::makeOwned<OrderedScope>(project_scope_, type_context_)
        );

        for (size_t const index : std::views::iota(size_t {0}, signature.arity()))
        {
            bbt::Signature::Parameter&        parameter = signature[index];
            utility::Shared<bbt::Value const> argument  = arguments[index];

            utility::Optional<utility::Shared<bbt::Value const>> variable =
                function_scope.declare(
                    parameter.name,
                    parameter.type,
                    false,
                    core::Location::project(),
                    reporter_
                );

            if (!variable.hasValue())
            {
                abort();
                return;
            }

            (*variable)->as<VariableRef>().value().write(deReference(argument));
        }

        run_point.pushLevel(function->body(), function->returnType(), function_scope);

        yield();
    }

    void BBT::doVisit(bbt::Subscript const& subscript)
    {
        utility::Shared<Reference const> indexed_reference =
            asReference(scope().getTemporary(subscript.indexed));

        utility::Shared<bbt::Value const> index_value =
            deReference(scope().getTemporary(subscript.index).read());
        if (!expectType(
                *type_context_.Size(),
                *index_value->type(),
                subscript.index.location
            ))
        {
            abort();
            return;
        }

        utility::Shared<bbt::Type const> indexed_type =
            indexed_reference->type()->getConstructingType(0);
        if (!indexed_type->isSubscriptDefined())
        {
            reporter_.error(diagnostics::TypeNotSubscriptable, subscript.indexed.location)
                << "Subscript on a non-subscriptable value of type "
                << indexed_type->annotated();
            abort();
            return;
        }

        size_t const index = deReference<bbt::Size>(index_value).value();

        if (!indexed_type->isSubscriptInBounds(index))
        {
            reporter_.error(diagnostics::SubscriptOutOfBounds, subscript.index.location)
                << "Subscript index " << index << " is out of bounds";
            abort();
            return;
        }

        scope()
            .getTemporary(subscript.destination)
            .write(
                Reference::make(
                    indexed_reference->address().subscript(index),
                    indexed_type->getSubscriptType(),
                    indexed_reference->type()->variability(),
                    type_context_
                )
            );
    }

    void BBT::doVisit(bbt::FunctionConstructor const& function_constructor)
    {
        utility::List<bbt::Signature::Parameter>   parameters      = {};
        std::map<core::Identifier, core::Location> seen_parameters = {};
        for (auto const& parameter : function_constructor.parameters)
        {
            utility::Shared<bbt::Value const> type_value =
                deReference(scope().getTemporary(parameter->type).read());
            if (!expectType(
                    *type_context_.Type(),
                    *type_value->type(),
                    parameter->type.location
                ))
            {
                abort();
                return;
            }

            auto const [previous, inserted] = seen_parameters.emplace(
                parameter->identifier,
                parameter->identifier.location()
            );
            if (!inserted)
            {
                reporter_.warning(
                    diagnostics::ParameterHidesParameter,
                    parameter->identifier.location()
                ) << "Parameter "
                  << parameter->identifier << " hides earlier parameter"
                  << core::Reporter::Label()
                  << "this parameter hides the earlier parameter"
                  << core::Reporter::Annotation(previous->second) << "Hidden parameter "
                  << parameter->identifier;
            }

            parameters.emplace_back(parameter->identifier, type_value.as<bbt::Type>());
        }

        bbt::Signature const signature =
            bbt::Signature(function_constructor.name, std::move(parameters));

        utility::Shared<bbt::Value const> return_type_value =
            deReference(scope().getTemporary(function_constructor.return_type).read());
        if (!expectType(
                *type_context_.Type(),
                *return_type_value->type(),
                function_constructor.return_type.location
            ))
        {
            abort();
            return;
        }

        utility::Shared<bbt::Type const> return_type = return_type_value.as<bbt::Type>();

        if (!return_type->equals(*type_context_.Unit())
            && !function_constructor.body->explicit_return_value_occurrence
                    .isAtLeastOnce())
        {
            reporter_.error(
                diagnostics::MissingReturnValue,
                function_constructor.body->location
            ) << "Not all paths return a value";
            abort();
            return;
        }

        utility::Shared<bbt::Function> function = utility::makeShared<bbt::Function>(
            signature,
            return_type,
            utility::Shared<bbt::Flow const>::alias(
                state_.current_run_point->flow,
                *function_constructor.body
            ),
            type_context_
        );

        scope().getTemporary(function_constructor.destination).write(function);
    }

    void BBT::doVisit(bbt::Constant const& constant)
    {
        scope().getTemporary(constant.destination).write(constant.value);
    }

    void BBT::doVisit(bbt::Default const& default_value)
    {
        utility::Shared<bbt::Value const> type_value =
            deReference(scope().getTemporary(default_value.type).read());
        if (!expectType(
                *type_context_.Type(),
                *type_value->type(),
                default_value.type.location
            ))
        {
            abort();
            return;
        }

        std::function<utility::Optional<utility::Shared<bbt::Value const>>(
            utility::Shared<bbt::Type const>
        )>
            get_default_value = [&](utility::Shared<bbt::Type const> type)
            -> utility::Optional<utility::Shared<bbt::Value const>> {
            // todo: should become default constructor call at some point

            if (*type == *type_context_.Bool())
                return bbt::Bool::make(false, type_context_);
            if (*type == *type_context_.Unit()) return bbt::Unit::make(type_context_);
            if (*type == *type_context_.Size()) return bbt::Size::make(0, type_context_);
            if (*type == *type_context_.Location())
                return bbt::Location::make(core::Location::project(), type_context_);
            if (*type == *type_context_.String())
                return bbt::String::make("", type_context_);

            if (*type == *type_context_.Float(core::Precision::HALF))
                return bbt::Float::makeZero(core::Precision::HALF, type_context_);
            if (*type == *type_context_.Float(core::Precision::SINGLE))
                return bbt::Float::makeZero(core::Precision::SINGLE, type_context_);
            if (*type == *type_context_.Float(core::Precision::DOUBLE))
                return bbt::Float::makeZero(core::Precision::DOUBLE, type_context_);
            if (*type == *type_context_.Float(core::Precision::QUAD))
                return bbt::Float::makeZero(core::Precision::QUAD, type_context_);

            if (type->isArray())
            {
                auto const& array_type   = type->as<bbt::ArrayType>();
                auto        element_type = type->getConstructingType(0);

                utility::Optional<utility::Shared<bbt::Value const>> default_element =
                    get_default_value(element_type);
                if (!default_element.hasValue()) return std::nullopt;

                return bbt::Array::make(
                    std::move(type),
                    utility::List(array_type.length(), default_element.value()),
                    type_context_
                );
            }

            reporter_.error(diagnostics::NoDefaultValue, default_value.type.location)
                << "Default initialization of type " << type->annotated()
                << ", which has no default value";
            abort();

            return std::nullopt;
        };

        utility::Optional<utility::Shared<bbt::Value const>> value =
            get_default_value(type_value.as<bbt::Type>());

        if (!value.hasValue()) abort();
        else scope().getTemporary(default_value.destination).write(value.value());
    }

    void BBT::doVisit(bbt::CurrentScope const& current_scope)
    {
        scope()
            .getTemporary(current_scope.destination)
            .write(ScopeRef::make(scope(), type_context_));
    }

    void BBT::doVisit(
        bbt::GetUnaryOperatorFunctionIdentifier const&
            get_unary_operator_function_identifier
    )
    {
        utility::Shared<bbt::Type const> type =
            scope()
                .getTemporary(get_unary_operator_function_identifier.type)
                .read()
                .as<bbt::Type>();

        utility::Optional<core::Identifier> operator_function_identifier =
            type->getUnaryOperatorFunctionIdentifier(
                get_unary_operator_function_identifier.op
            );

        if (!operator_function_identifier.hasValue())
        {
            reporter_.error(
                diagnostics::UndefinedUnaryOperator,
                get_unary_operator_function_identifier.location
            ) << "Operator '"
              << get_unary_operator_function_identifier.op.toString()
              << "' is not defined for type " << type->annotated();
            abort();
            return;
        }

        scope()
            .getTemporary(get_unary_operator_function_identifier.destination)
            .write(
                bbt::Identifier::make(operator_function_identifier.value(), type_context_)
            );
    }

    void BBT::doVisit(
        bbt::GetBinaryOperatorFunctionIdentifier const&
            get_binary_operator_function_identifier
    )
    {
        utility::Shared<bbt::Type const> left_type =
            scope()
                .getTemporary(get_binary_operator_function_identifier.left_type)
                .read()
                .as<bbt::Type>();
        utility::Shared<bbt::Type const> right_type =
            scope()
                .getTemporary(get_binary_operator_function_identifier.right_type)
                .read()
                .as<bbt::Type>();

        utility::Optional<core::Identifier> operator_function_identifier =
            left_type->getBinaryOperatorFunctionIdentifier(
                get_binary_operator_function_identifier.op,
                *right_type
            );

        if (!operator_function_identifier.hasValue())
        {
            reporter_.error(
                diagnostics::UndefinedBinaryOperator,
                get_binary_operator_function_identifier.location
            ) << "Operator '"
              << get_binary_operator_function_identifier.op.toString()
              << "' is not defined for types " << left_type->annotated() << " and "
              << right_type->annotated();
            abort();
            return;
        }

        scope()
            .getTemporary(get_binary_operator_function_identifier.destination)
            .write(
                bbt::Identifier::make(operator_function_identifier.value(), type_context_)
            );
    }

    void BBT::doVisit(bbt::TypeOf const& type_of)
    {
        utility::List<utility::Shared<bbt::Type const>> types;
        for (auto const& expression : type_of.values)
        {
            types.emplace_back(scope().getTemporary(expression.get()).read()->type());
        }

        utility::Optional<utility::Shared<bbt::Type const>> common_type;
        if (expectCommonType(types, &common_type, type_of.location))
        {
            scope().getTemporary(type_of.destination).write(*common_type);
        }
        else
        {
            abort();
        }
    }

    void BBT::doVisit(bbt::ArrayTypeConstructor const& array_type)
    {
        utility::Shared<bbt::Value const> element_type_value =
            deReference(scope().getTemporary(array_type.element_type).read());
        if (!expectType(
                *type_context_.Type(),
                *element_type_value->type(),
                array_type.element_type.location
            ))
        {
            abort();
            return;
        }

        utility::Shared<bbt::Value const> length_value =
            deReference(scope().getTemporary(array_type.length).read());
        if (!expectType(
                *type_context_.Size(),
                *length_value->type(),
                array_type.length.location
            ))
        {
            abort();
            return;
        }

        utility::Shared<bbt::Type const> element_type =
            element_type_value.as<bbt::Type>();
        size_t const length = deReference<bbt::Size>(length_value).value();

        scope()
            .getTemporary(array_type.destination)
            .write(type_context_.Array(std::move(element_type), length));
    }

    void BBT::doVisit(bbt::ArrayConstructor const& array_constructor)
    {
        if (array_constructor.elements.empty()
            && array_constructor.element_type == nullptr)
        {
            // todo: once type inference exists, '[]' should be allowed

            reporter_.error(diagnostics::UntypedEmptyArray, array_constructor.location)
                << "Empty array constructor without an element type";
            abort();
            return;
        }

        utility::Optional<utility::Shared<bbt::Type const>> element_type;
        if (array_constructor.element_type != nullptr)
        {
            utility::Shared<bbt::Value const> element_type_value =
                deReference(scope().getTemporary(*array_constructor.element_type).read());
            if (!expectType(
                    *type_context_.Type(),
                    *element_type_value->type(),
                    array_constructor.element_type->location
                ))
            {
                abort();
                return;
            }

            element_type = element_type_value.as<bbt::Type>();
        }

        utility::List<utility::Shared<bbt::Value const>> elements;
        utility::List<utility::Shared<bbt::Type const>>  element_types;

        for (auto const& element : array_constructor.elements)
        {
            utility::Shared<bbt::Value const> value =
                deReference(scope().getTemporary(element.get()).read());

            elements.emplace_back(value);
            element_types.emplace_back(value->type());
        }

        if (!element_type.hasValue()
            && !expectCommonType(
                element_types,
                &element_type,
                array_constructor.location
            ))
        {
            abort();
            return;
        }

        assert(element_type.hasValue());

        for (size_t const index : std::views::iota(size_t {0}, elements.size()))
        {
            if (!expectType(
                    *element_type.value(),
                    *elements[index]->type(),
                    array_constructor.elements[index].get().location
                ))
            {
                abort();
                return;
            }
        }

        utility::Shared<bbt::Type const> array_type =
            type_context_.Array(element_type.value(), elements.size());
        scope()
            .getTemporary(array_constructor.destination)
            .write(
                bbt::Array::make(
                    std::move(array_type),
                    std::move(elements),
                    type_context_
                )
            );
    }

    void BBT::doVisit([[maybe_unused]] bbt::OrderedScopeEnter const& scope_enter)
    {
        state_.current_scope = &scope().addChildScope(
            utility::makeOwned<OrderedScope>(scope(), type_context_)
        );
    }

    void BBT::doVisit([[maybe_unused]] bbt::OrderedScopeExit const& scope_exit)
    {
        Scope& child_scope = scope();

        state_.current_scope = child_scope.parent();
        state_.current_scope->removeChildScope(child_scope);

        // todo: destructors and stuff, clean up value storage
    }

    void BBT::doVisit(bbt::SetReturnValue const& set_return_value)
    {
        assert(!state_.return_value.hasValue());

        utility::Shared<bbt::Value const> value =
            deReference(scope().getTemporary(set_return_value.value).read());
        if (state_.current_run_point->return_type.hasValue())
        {
            bool const ok = expectType(
                *state_.current_run_point->return_type.value(),
                *value->type(),
                set_return_value.value.location
            );
            (void) ok; // We assign anyway so that later checks are not confused.
        }
        state_.return_value = value;
    }
}
