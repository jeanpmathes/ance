#include "ance/bbt/Segmenter.Implementation.h"

#include "ance/bbt/Value.h"

#include "ance/bbt/intrinsics/Intrinsics.h"

namespace ance::bbt::segmentation
{
    Result RET::doVisit(rst::RunnableDeclaration const& runnable)
    {
        Builder builder(*this);
        builder.addSegmented(*runnable.body);
        return builder.take();
    }

    Result RET::doVisit(rst::NameDeclaration const& variable_declaration)
    {
        Builder builder(*this);

        auto& type_tmp = builder.addTemporary(
            "NameDeclaration_Type",
            variable_declaration.type->location
        );
        builder.addSegmented(*variable_declaration.type, type_tmp);

        auto& value_tmp =
            builder.addTemporary("NameDeclaration_Value", variable_declaration.location);
        if (variable_declaration.value.hasValue())
        {
            builder.addSegmented(**variable_declaration.value, value_tmp);
        }
        else
        {
            builder.addStatement<Default>(
                type_tmp,
                value_tmp,
                variable_declaration.location
            );
        }

        auto& scope_tmp =
            builder.addTemporary("NameDeclaration_Scope", variable_declaration.location);
        builder.addStatement<CurrentScope>(scope_tmp, variable_declaration.location);

        auto& identifier_tmp = builder.addTemporary(
            "NameDeclaration_Identifier",
            variable_declaration.location
        );
        builder.addStatement<Constant>(
            Identifier::make(variable_declaration.identifier, type_context_),
            identifier_tmp,
            variable_declaration.location
        );

        auto& is_variable_tmp = builder.addTemporary(
            "NameDeclaration_IsVariable",
            variable_declaration.location
        );
        builder.addStatement<Constant>(
            Bool::make(false, type_context_),
            is_variable_tmp,
            variable_declaration.location
        );

        auto& declared_tmp = builder.addTemporary(
            "NameDeclaration_Declared",
            variable_declaration.location
        );
        {
            utility::List<std::reference_wrapper<Temporary const>> args;
            args.emplace_back(scope_tmp);
            args.emplace_back(identifier_tmp);
            args.emplace_back(is_variable_tmp);
            args.emplace_back(type_tmp);
            builder.addStatement<Intrinsic>(
                intrinsics::Declare::make(),
                std::move(args),
                declared_tmp,
                variable_declaration.location
            );
        }

        auto& ref_tmp =
            builder.addTemporary("NameDeclaration_Ref", variable_declaration.location);
        builder
            .addStatement<Access>(declared_tmp, ref_tmp, variable_declaration.location);
        builder.addStatement<Store>(ref_tmp, value_tmp, variable_declaration.location);

        return builder.take();
    }
}
