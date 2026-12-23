#include "ance/bbt/Segmenter.Implementation.h"

#include <format>
#include <ranges>

#include "ance/core/Constants.h"

#include "ance/bbt/Value.h"

#include "ance/bbt/intrinsics/Intrinsics.h"

namespace ance::bbt::segmentation
{
    Result RET::doVisit(rst::ErrorExpression const& error)
    {
        Builder builder(*this);

        builder.addStatement<ErrorStatement>(error.location);

        return builder.take();
    }

    Result RET::doVisit(rst::Intrinsic const& intrinsic)
    {
        Builder builder(*this);

        auto& name_tmp = builder.addTemporary("Intrinsic_Name", intrinsic.name->location);
        builder.addSegmented(*intrinsic.name, name_tmp);

        utility::List<std::reference_wrapper<Temporary const>> arguments;
        arguments.emplace_back(name_tmp);

        for (size_t const index :
             std::views::iota(size_t {0}, intrinsic.arguments.size()))
        {
            auto& argument_tmp = builder.addTemporary(
                std::format("Intrinsic_Argument{}", index),
                intrinsic.arguments[index]->location
            );
            builder.addSegmented(*intrinsic.arguments[index], argument_tmp);

            arguments.emplace_back(argument_tmp);
        }

        builder.addStatement<Intrinsic>(
            intrinsics::CallIntrinsic::make(),
            std::move(arguments),
            destination(),
            intrinsic.location
        );

        return builder.take();
    }

    Result RET::doVisit(rst::BlockExpression const& block_expression)
    {
        return segmentInOrderedScope(
            block_expression,
            [this](Builder& builder, rst::BlockExpression const& node) {
                for (auto& statement : node.statements)
                {
                    builder.addSegmented(*statement);
                }

                if (!node.result.hasValue())
                {
                    builder.addStatement<Constant>(
                        Unit::make(type_context_),
                        destination(),
                        node.location
                    );
                    return;
                }

                auto& result_tmp =
                    builder.addTemporary("BlockExpression_Result", node.location);
                builder.addSegmented(**node.result, result_tmp);
                builder
                    .addStatement<Dereference>(result_tmp, destination(), node.location);
            }
        );
    }

    Result RET::doVisit(rst::Parenthesis const& parenthesis)
    {
        Builder builder(*this);

        builder.addSegmented(*parenthesis.contained, destination());

        return builder.take();
    }

    Result RET::doVisit(rst::Access const& access)
    {
        Builder builder(*this);

        builder.addAccess(access.identifier, destination(), access.location);

        return builder.take();
    }

    Result RET::doVisit(rst::Call const& call)
    {
        Builder builder(*this);

        auto& callee_tmp = builder.addTemporary("Call_Callee", call.callee->location);
        builder.addSegmented(*call.callee, callee_tmp);

        utility::List<std::reference_wrapper<Temporary const>> arguments;
        for (size_t const index : std::views::iota(size_t {0}, call.arguments.size()))
        {
            auto& argument_tmp = builder.addTemporary(
                std::format("Call_Argument{}", index),
                call.arguments[index]->location
            );
            builder.addSegmented(*call.arguments[index], argument_tmp);

            arguments.emplace_back(argument_tmp);
        }

        builder.addStatement<Call>(
            callee_tmp,
            std::move(arguments),
            destination(),
            call.location
        );

        return builder.take();
    }

    Result RET::doVisit(rst::Subscript const& subscript)
    {
        Builder builder(*this);

        auto& indexed_tmp =
            builder.addTemporary("Subscript_Indexed", subscript.indexed->location);
        builder.addSegmented(*subscript.indexed, indexed_tmp);

        auto& index_tmp =
            builder.addTemporary("Subscript_Index", subscript.index->location);
        builder.addSegmented(*subscript.index, index_tmp);

        builder.addStatement<Subscript>(
            indexed_tmp,
            index_tmp,
            destination(),
            subscript.location
        );

        return builder.take();
    }

    Result RET::doVisit(rst::Lambda const& lambda)
    {
        Builder builder(*this);

        utility::List<utility::Owned<Parameter>> parameters;
        for (auto const& parameter : lambda.parameters)
        {
            auto& parameter_type_tmp =
                builder.addTemporary("Lambda_ParameterType", parameter->type->location);
            builder.addSegmented(*parameter->type, parameter_type_tmp);
            parameters.push_back(
                utility::makeOwned<Parameter>(
                    parameter->identifier,
                    parameter_type_tmp,
                    parameter->location
                )
            );
        }

        core::Location const return_type_location = lambda.return_type.hasValue()
                                                      ? (*lambda.return_type)->location
                                                      : lambda.location;

        auto& return_type_tmp =
            builder.addTemporary("Lambda_ReturnType", return_type_location);
        if (lambda.return_type.hasValue())
        {
            builder.addSegmented(**lambda.return_type, return_type_tmp);
        }
        else
        {
            // todo: as soon as we have custom types, we would need this access here to be in the global scope, e.g. a global:: prefix
            // todo: or as long as that is not done, just a new type of expression that contains an enum of important types
            builder.addAccess(
                core::Identifier::make(core::UNIT_TYPE_NAME, core::Location::core()),
                return_type_tmp,
                lambda.location
            );
        }

        core::Identifier const name = lambda.name.hasValue()
                                        ? *lambda.name
                                        : core::Identifier::make(
                                              std::format("Lambda'{}", lambda_counter_++),
                                              lambda.location
                                          );

        utility::Owned<Flow> flow = apply(*lambda.body, true, "Function");

        builder.addStatement<FunctionConstructor>(
            name,
            std::move(parameters),
            return_type_tmp,
            std::move(flow),
            destination(),
            lambda.location
        );

        return builder.take();
    }

    Result RET::doVisit(rst::UnitLiteral const& unit_literal)
    {
        Builder builder(*this);

        builder.addStatement<Constant>(
            Unit::make(type_context_),
            destination(),
            unit_literal.location
        );

        return builder.take();
    }

    Result RET::doVisit(rst::SizeLiteral const& size_literal)
    {
        Builder builder(*this);

        builder.addStatement<Constant>(
            Size::make(size_literal.value, type_context_),
            destination(),
            size_literal.location
        );

        return builder.take();
    }

    Result RET::doVisit(rst::FloatingPointLiteral const& floating_point_literal)
    {
        Builder builder(*this);

        builder.addStatement<Constant>(
            Float::make(
                floating_point_literal.value,
                floating_point_literal.precision,
                type_context_
            ),
            destination(),
            floating_point_literal.location
        );

        return builder.take();
    }

    Result RET::doVisit(rst::StringLiteral const& string_literal)
    {
        Builder builder(*this);

        builder.addStatement<Constant>(
            String::make(string_literal.value, type_context_),
            destination(),
            string_literal.location
        );

        return builder.take();
    }

    Result RET::doVisit(rst::BoolLiteral const& bool_literal)
    {
        Builder builder(*this);

        builder.addStatement<Constant>(
            Bool::make(bool_literal.value, type_context_),
            destination(),
            bool_literal.location
        );

        return builder.take();
    }

    Result RET::doVisit(rst::Here const& here)
    {
        Builder builder(*this);

        builder.addStatement<Constant>(
            Location::make(here.location, type_context_),
            destination(),
            here.location
        );

        return builder.take();
    }

    Result RET::doVisit(rst::UnaryOperation const& unary_operation)
    {
        Builder builder(*this);

        auto& operand_tmp = builder.addTemporary(
            "UnaryOperation_Operand",
            unary_operation.operand->location
        );
        builder.addSegmented(*unary_operation.operand, operand_tmp);

        auto& operand_dereferenced_tmp = builder.addTemporary(
            "UnaryOperation_Operand_Dereferenced",
            unary_operation.operand->location
        );
        builder.addStatement<Dereference>(
            operand_tmp,
            operand_dereferenced_tmp,
            unary_operation.operand->location
        );

        auto& operand_type_tmp =
            builder.addTemporary("UnaryOperation_Operand_Type", unary_operation.location);
        {
            utility::List<std::reference_wrapper<Temporary const>> type_args;
            type_args.emplace_back(operand_dereferenced_tmp);
            builder.addStatement<TypeOf>(
                std::move(type_args),
                operand_type_tmp,
                unary_operation.location
            );
        }

        auto& operator_function_identifier_tmp = builder.addTemporary(
            "UnaryOperation_OperatorFunctionIdentifier",
            unary_operation.location
        );
        builder.addStatement<GetUnaryOperatorFunctionIdentifier>(
            unary_operation.op,
            operand_type_tmp,
            operator_function_identifier_tmp,
            unary_operation.location
        );

        auto& operator_scope_tmp = builder.addTemporary(
            "UnaryOperation_OperatorScope",
            unary_operation.location
        );
        builder.addStatement<CurrentScope>(operator_scope_tmp, unary_operation.location);

        auto& operator_resolved_tmp = builder.addTemporary(
            "UnaryOperation_OperatorResolved",
            unary_operation.location
        );
        {
            utility::List<std::reference_wrapper<Temporary const>> resolve_args;
            resolve_args.emplace_back(operator_scope_tmp);
            resolve_args.emplace_back(operator_function_identifier_tmp);
            builder.addStatement<Intrinsic>(
                intrinsics::Resolve::make(),
                std::move(resolve_args),
                operator_resolved_tmp,
                unary_operation.location
            );
        }

        auto& operator_function_tmp = builder.addTemporary(
            "UnaryOperation_OperatorFunction",
            unary_operation.location
        );
        builder.addStatement<Access>(
            operator_resolved_tmp,
            operator_function_tmp,
            unary_operation.location
        );

        {
            utility::List<std::reference_wrapper<Temporary const>> call_args;
            call_args.emplace_back(operand_dereferenced_tmp);
            builder.addStatement<Call>(
                operator_function_tmp,
                std::move(call_args),
                destination(),
                unary_operation.location
            );
        }

        return builder.take();
    }

    Result RET::doVisit(rst::BinaryOperation const& binary_operation)
    {
        Builder builder(*this);

        auto& left_tmp =
            builder.addTemporary("BinaryOperation_Left", binary_operation.left->location);
        builder.addSegmented(*binary_operation.left, left_tmp);

        auto& left_dereferenced_tmp = builder.addTemporary(
            "BinaryOperation_Left_Dereferenced",
            binary_operation.left->location
        );
        builder.addStatement<Dereference>(
            left_tmp,
            left_dereferenced_tmp,
            binary_operation.left->location
        );

        auto& right_tmp = builder.addTemporary(
            "BinaryOperation_Right",
            binary_operation.right->location
        );
        builder.addSegmented(*binary_operation.right, right_tmp);

        auto& right_dereferenced_tmp = builder.addTemporary(
            "BinaryOperation_Right_Dereferenced",
            binary_operation.right->location
        );
        builder.addStatement<Dereference>(
            right_tmp,
            right_dereferenced_tmp,
            binary_operation.right->location
        );

        auto& left_type_tmp =
            builder.addTemporary("BinaryOperation_Left_Type", binary_operation.location);
        {
            utility::List<std::reference_wrapper<Temporary const>> type_args;
            type_args.emplace_back(left_dereferenced_tmp);
            builder.addStatement<TypeOf>(
                std::move(type_args),
                left_type_tmp,
                binary_operation.location
            );
        }

        auto& right_type_tmp =
            builder.addTemporary("BinaryOperation_Right_Type", binary_operation.location);
        {
            utility::List<std::reference_wrapper<Temporary const>> type_args;
            type_args.emplace_back(right_dereferenced_tmp);
            builder.addStatement<TypeOf>(
                std::move(type_args),
                right_type_tmp,
                binary_operation.location
            );
        }

        auto& operator_function_identifier_tmp = builder.addTemporary(
            "BinaryOperation_OperatorFunctionIdentifier",
            binary_operation.location
        );
        builder.addStatement<GetBinaryOperatorFunctionIdentifier>(
            binary_operation.op,
            left_type_tmp,
            right_type_tmp,
            operator_function_identifier_tmp,
            binary_operation.location
        );

        auto& operator_scope_tmp = builder.addTemporary(
            "BinaryOperation_OperatorScope",
            binary_operation.location
        );
        builder.addStatement<CurrentScope>(operator_scope_tmp, binary_operation.location);

        auto& operator_resolved_tmp = builder.addTemporary(
            "BinaryOperation_OperatorResolved",
            binary_operation.location
        );
        {
            utility::List<std::reference_wrapper<Temporary const>> resolve_args;
            resolve_args.emplace_back(operator_scope_tmp);
            resolve_args.emplace_back(operator_function_identifier_tmp);
            builder.addStatement<Intrinsic>(
                intrinsics::Resolve::make(),
                std::move(resolve_args),
                operator_resolved_tmp,
                binary_operation.location
            );
        }

        auto& operator_function_tmp = builder.addTemporary(
            "BinaryOperation_OperatorFunction",
            binary_operation.location
        );
        builder.addStatement<Access>(
            operator_resolved_tmp,
            operator_function_tmp,
            binary_operation.location
        );

        {
            utility::List<std::reference_wrapper<Temporary const>> call_args;
            call_args.emplace_back(left_dereferenced_tmp);
            call_args.emplace_back(right_dereferenced_tmp);
            builder.addStatement<Call>(
                operator_function_tmp,
                std::move(call_args),
                destination(),
                binary_operation.location
            );
        }

        return builder.take();
    }

    Result RET::doVisit(rst::TypeOf const& type_of)
    {
        Builder builder(*this);

        utility::List<std::reference_wrapper<Temporary const>> arguments;
        for (auto const& expression : type_of.expressions)
        {
            auto& value_tmp = builder.addTemporary("TypeOf_Value", expression->location);
            builder.addSegmented(*expression, value_tmp);
            arguments.emplace_back(value_tmp);
        }

        builder
            .addStatement<TypeOf>(std::move(arguments), destination(), type_of.location);

        return builder.take();
    }

    Result RET::doVisit(rst::ArrayTypeConstructor const& array_type)
    {
        Builder builder(*this);

        auto& element_type_tmp = builder.addTemporary(
            "ArrayType_ElementType",
            array_type.element_type->location
        );
        builder.addSegmented(*array_type.element_type, element_type_tmp);

        auto& length_tmp =
            builder.addTemporary("ArrayType_Length", array_type.length->location);
        builder.addSegmented(*array_type.length, length_tmp);

        builder.addStatement<ArrayTypeConstructor>(
            element_type_tmp,
            length_tmp,
            destination(),
            array_type.location
        );

        return builder.take();
    }

    Result RET::doVisit(rst::ArrayConstructor const& array_constructor)
    {
        Builder builder(*this);

        Temporary const* element_type_tmp = nullptr;
        if (array_constructor.element_type.hasValue())
        {
            element_type_tmp = &builder.addTemporary(
                "ArrayConstructor_ElementType",
                array_constructor.element_type.value()->location
            );
            builder.addSegmented(**array_constructor.element_type, *element_type_tmp);
        }

        utility::List<std::reference_wrapper<Temporary const>> elements;
        for (size_t const index :
             std::views::iota(size_t {0}, array_constructor.elements.size()))
        {
            auto& element_tmp = builder.addTemporary(
                std::format("ArrayConstructor_Element{}", index),
                array_constructor.elements[index]->location
            );
            builder.addSegmented(*array_constructor.elements[index], element_tmp);
            elements.emplace_back(element_tmp);
        }

        builder.addStatement<ArrayConstructor>(
            element_type_tmp,
            std::move(elements),
            destination(),
            array_constructor.location
        );

        return builder.take();
    }
}
