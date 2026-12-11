#include "Printer.h"

#include <ranges>

#include "ance/core/Printer.h"
#include "ance/est/Node.h"

struct ance::est::Printer::Implementation
{
    class EST final : public Visitor<>, core::Printer
    {
      public:
        using Visitor::visit;

        explicit EST(std::ostream& out) : Printer(out) {}
        ~EST() override = default;

        void print(Statement const& statement)
        {
            if (statement.isCompound()) line();
            visit(statement);
        }

        using Printer::print;

      protected:
        using Visitor::doVisit;

        void doVisit(File const& file) override
        {
            bool first = true;

            for (auto const& declaration : file.declarations)
            {
                if (!first) line();
                first = false;

                visit(*declaration);
                line();
            }
        }

        void doVisit(RunnableDeclaration const& runnable) override
        {
            print("do ");
            print(*runnable.body);
        }

        void doVisit(NameDeclaration const& variable_declaration) override
        {
            print(variable_declaration.access_modifier);
            print(" ");
            if (variable_declaration.execution_modifier
                != core::ExecutionModifier::ANY_EXECUTION)
            {
                print(variable_declaration.execution_modifier);
                print(" ");
            }
            print(variable_declaration.identifier);
            print(": ");
            visit(*variable_declaration.type);
            print(" ");
            print(variable_declaration.assigner);
            print(" ");
            if (variable_declaration.value.hasValue())
            {
                visit(**variable_declaration.value);
            }
            else
            {
                print("default");
            }
            print(";");
        }

        void doVisit(ErrorStatement const&) override
        {
            print("// error");
        }

        void doVisit(Pass const&) override
        {
            print("pass;");
        }

        void doVisit(Block const& block) override
        {
            if (block.statements.empty())
            {
                print("{}");
                return;
            }

            print("{");
            line();
            enter();

            for (auto& statement : block.statements)
            {
                visit(*statement);
                line();
            }

            exit();
            print("}");
        }

        void doVisit(Independent const& independent) override
        {
            visit(*independent.expression);
            print(";");
        }

        void doVisit(Assignment const& assignment) override
        {
            visit(*assignment.assignee);
            print(" ");
            print(assignment.assigner);
            print(" ");
            visit(*assignment.value);
            print(";");
        }

        void doVisit(If const& if_statement) override
        {
            print("if ");
            visit(*if_statement.condition);
            print(" then ");
            print(*if_statement.true_block);
            line();
            print("else ");
            print(*if_statement.false_block);
        }

        void doVisit(Loop const& loop) override
        {
            print("loop ");
            print(*loop.body);
        }

        void doVisit(Break const&) override
        {
            print("break;");
        }

        void doVisit(Continue const&) override
        {
            print("continue;");
        }

        void doVisit(Match const& match_statement) override
        {
            print("match ");
            visit(*match_statement.value);
            print(" with");
            line();
            print("{");
            line();
            enter();

            for (auto& match_case : match_statement.cases)
            {
                visit(*match_case);
                line();
            }

            exit();
            print("}");
        }

        void doVisit(Return const& return_statement) override
        {
            print("return");

            if (return_statement.value.hasValue())
            {
                print(" ");
                visit(**return_statement.value);
            }

            print(";");
        }

        void doVisit(Bind const& bind) override
        {
            print(bind.variability.toBindingKeyword());
            print(" ");
            print(bind.identifier);
            print(": ");
            visit(*bind.type);
            print(" ");
            print(bind.assigner);
            print(" ");

            if (bind.value.hasValue())
            {
                visit(**bind.value);
            }
            else
            {
                print("default");
            }

            print(";");
        }

        void doVisit(Erase const& erase) override
        {
            print("erase ");
            print(erase.identifier);
            print(";");
        }

        void doVisit(Assert const& assert) override
        {
            print("assert ");
            visit(*assert.condition);
            print(";");
        }

        void doVisit(ErrorExpression const&) override
        {
            print("/* error */");
        }

        void doVisit(Intrinsic const& intrinsic) override
        {
            print("intrinsic ");
            visit(*intrinsic.name);
            print(" args (");

            for (size_t const index :
                 std::views::iota(size_t {0}, intrinsic.arguments.size()))
            {
                visit(*intrinsic.arguments[index]);
                if (index + 1 < intrinsic.arguments.size()) print(", ");
            }

            print(")");
        }

        void doVisit(BlockExpression const& block_expression) override
        {
            print("{");
            line();
            enter();
            for (auto& statement : block_expression.statements)
            {
                visit(*statement);
                line();
            }
            print("=> ");
            visit(*block_expression.result);
            line();
            exit();
            print("}");
        }

        void doVisit(Parenthesis const& parenthesis) override
        {
            print("(");
            visit(*parenthesis.contained);
            print(")");
        }

        void doVisit(Call const& call) override
        {
            visit(*call.callee);
            print("(");

            for (size_t const index : std::views::iota(size_t {0}, call.arguments.size()))
            {
                if (index > 0) print(", ");
                visit(*call.arguments[index]);
            }

            print(")");
        }

        void doVisit(Subscript const& subscript) override
        {
            visit(*subscript.indexed);
            print("[");
            visit(*subscript.index);
            print("]");
        }

        void doVisit(
            FunctionConstructor const& function_constructor
        ) override // todo: not sure whether I am actually a fan of this
        {
            print("Function(Signature(#");
            print(function_constructor.name);
            print(", [");

            for (size_t const index :
                 std::views::iota(size_t {0}, function_constructor.parameters.size()))
            {
                if (index > 0) print(", ");
                print("(");
                visit(*function_constructor.parameters[index]->type);
                print(", ");
                print(function_constructor.parameters[index]->identifier);
                print(")");
            }

            print("]), ");
            visit(*function_constructor.return_type);
            print(
                ", Capture()"
            ); // todo: Capture could take a list of entries, each entry is name + type + (either value or reference)
            print(", code ");
            visit(*function_constructor.body);
            print(")");
        }

        void doVisit(Access const& access) override
        {
            print(access.identifier);
        }

        void doVisit(UnitLiteral const&) override
        {
            print("()");
        }

        void doVisit(SizeLiteral const& size_literal) override
        {
            print(size_literal.value);
        }

        void doVisit(FloatingPointLiteral const& floating_point_literal) override
        {
            print(floating_point_literal.value);
            print(floating_point_literal.precision);
        }

        void doVisit(StringLiteral const& string_literal) override
        {
            print("\"" + string_literal.value + "\"");
        }

        void doVisit(BoolLiteral const& bool_literal) override
        {
            print(bool_literal.value ? "true" : "false");
        }

        void doVisit(Default const& default_value) override
        {
            print("default (");
            visit(*default_value.type);
            print(")");
        }

        void doVisit(Here const&) override
        {
            print("here");
        }

        void doVisit(UnaryOperation const& unary_operation) override
        {
            print(unary_operation.op.toString());
            print(" ");
            visit(*unary_operation.operand);
        }

        void doVisit(BinaryOperation const& binary_operation) override
        {
            visit(*binary_operation.left);
            print(" ");
            print(binary_operation.op);
            print(" ");
            visit(*binary_operation.right);
        }

        void doVisit(TypeOf const& type_of) override
        {
            print("typeof(");

            for (size_t const index :
                 std::views::iota(size_t {0}, type_of.expressions.size()))
            {
                visit(*type_of.expressions[index]);
                if (index + 1 < type_of.expressions.size()) print(", ");
            }

            print(")");
        }

        void doVisit(ArrayTypeConstructor const& array_type) override
        {
            print("[");
            visit(*array_type.element_type);
            print("; ");
            visit(*array_type.length);
            print("]");
        }

        void doVisit(ArrayConstructor const& array_constructor) override
        {
            print("[");

            if (array_constructor.element_type.hasValue())
            {
                visit(**array_constructor.element_type);
                print(" | ");
            }

            for (size_t const index :
                 std::views::iota(size_t {0}, array_constructor.elements.size()))
            {
                visit(*array_constructor.elements[index]);
                if (index + 1 < array_constructor.elements.size()) print(", ");
            }

            print("]");
        }

        void doVisit(MatchCase const& match_case) override
        {
            if (!match_case.patterns.empty())
            {
                for (size_t const index :
                     std::views::iota(size_t {0}, match_case.patterns.size()))
                {
                    visit(*match_case.patterns[index]);
                    if (index + 1 < match_case.patterns.size()) print(" | ");
                }
            }
            else
            {
                print("default");
            }

            print(" => ");
            print(*match_case.body);
        }

        void doVisit(Parameter const& parameter) override
        {
            print(parameter.identifier);
            print(": ");
            visit(*parameter.type);
        }
    };

    explicit Implementation(std::ostream& out) : out_(out) {}

    template<typename T>
    void print(T const& node) const
    {
        utility::Owned<EST> est = utility::makeOwned<EST>(out_);
        est->visit(node);
    }

  private:
    std::ostream& out_;
};

ance::est::Printer::Printer(std::ostream& out)
    : implementation_(utility::makeOwned<Implementation>(out))
{}
ance::est::Printer::~Printer() = default;

void ance::est::Printer::print(File const& file) const
{
    implementation_->print(file);
}

void ance::est::Printer::print(Declaration const& declaration) const
{
    implementation_->print(declaration);
}

void ance::est::Printer::print(Statement const& statement) const
{
    implementation_->print(statement);
}
