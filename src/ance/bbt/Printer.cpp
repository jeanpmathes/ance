#include "ance/bbt/Printer.h"

#include <queue>
#include <ranges>
#include <unordered_set>

#include "ance/core/Printer.h"

#include "ance/bbt/Node.h"
#include "ance/bbt/Value.h"

struct ance::bbt::Printer::Implementation
{
    class BBT final : public Visitor<>, core::Printer
    {
      public:
        using Visitor::visit;

        explicit BBT(std::ostream& out) : Printer(out) {}
        ~BBT() override = default;

      protected:
        using Visitor::doVisit;

        void doVisit(Flows const& flows) override
        {
            for (auto const& flow : flows.flows)
            {
                visit(*flow);
            }
        }

        void doVisit(UnorderedScope const& scope) override
        {
            for (auto const& flow : scope.flows)
            {
                visit(*flow);
            }
        }

        void doVisit(Flow const& flow) override
        {
            auto [_, inserted] = printed_flows_.insert(&flow);
            if (!inserted) return;

            bool const is_top_level_flow = flow_depth_ == 0;
            flow_depth_++;

            print("flow ");
            print(flow.id());
            print(":");
            line();
            enter();

            for (auto& block : flow.blocks)
            {
                visit(*block);
                line();
            }

            exit();

            if (is_top_level_flow)
            {
                while (!nested_flows_to_print_.empty())
                {
                    visit(*nested_flows_to_print_.front());
                    nested_flows_to_print_.pop();
                }

                printed_flows_.clear();
            }

            flow_depth_--;
        }

        void doVisit(BasicBlock const& block) override
        {
            print("block ");
            print(std::to_string(block.id));
            line();
            enter();

            print("begin");
            line();
            enter();

            for (auto& statement : block.statements)
            {
                visit(*statement);
                line();
            }

            exit();

            print("end");
            line();

            visit(*block.link);

            exit();
            line();
        }

        void doVisit(ErrorLink const&) override
        {
            print("/* error */");
        }

        void doVisit(Return const&) override
        {
            print("return ()");
        }

        void doVisit(Branch const& branch_link) override
        {
            print("branch (");
            print(std::to_string(branch_link.true_branch.id));
            print(", ");
            print(std::to_string(branch_link.false_branch.id));
            print(") on ");
            print(branch_link.condition.id());
        }

        void doVisit(Jump const& jump_link) override
        {
            print("jump (");
            print(std::to_string(jump_link.target.id));
            print(")");
        }

        void doVisit(Switch const& match_link) override
        {
            print("switch (");
            print(match_link.condition.id());
            print(")");
            line();
            print("{");
            line();
            enter();

            for (auto& switch_case : match_link.cases)
            {
                visit(*switch_case);
                line();
            }

            exit();
            print("}");
        }

        void doVisit(ErrorStatement const&) override
        {
            print("// error");
        }

        void doVisit(Assert const& assert) override
        {
            print("assert ");
            print(assert.condition.id());
            print(";");
        }

        void doVisit(Store const& store) override
        {
            print("store ");
            print(store.value.id());
            print(" at ");
            print(store.target.id());
            print(";");
        }

        void doVisit(Access const& access) override
        {
            print(access.destination.id());
            print(" ");
            print(core::Assigner::MOVE_ASSIGNMENT);
            print(" access ");
            print(access.variable.id());
            print(";");
        }

        void doVisit(Temporary const& temporary) override
        {
            print("temporary ");
            print(temporary.id());
            print(";");
        }

        void doVisit(Dereference const& dereference) override
        {
            print(dereference.destination.id());
            print(" ");
            print(core::Assigner::MOVE_ASSIGNMENT);
            print(" dereference ");
            print(dereference.target.id());
            print(";");
        }

        void doVisit(Intrinsic const& intrinsic) override
        {
            print(intrinsic.destination.id());
            print(" ");
            print(core::Assigner::MOVE_ASSIGNMENT);
            print(" intrinsic ");
            print(intrinsic.intrinsic->toString());
            print(" (");

            for (size_t const index :
                 std::views::iota(size_t {0}, intrinsic.arguments.size()))
            {
                if (index > 0) print(", ");
                print(intrinsic.arguments[index].get().id());
            }

            print(");");
        }

        void doVisit(Call const& call) override
        {
            print(call.destination.id());
            print(" ");
            print(core::Assigner::MOVE_ASSIGNMENT);
            print(" call ");
            print(call.called.id());
            print(" (");

            for (size_t const index : std::views::iota(size_t {0}, call.arguments.size()))
            {
                print(call.arguments[index].get().id());
                if (index + 1 < call.arguments.size()) print(", ");
            }

            print(");");
        }

        void doVisit(Subscript const& subscript) override
        {
            print(subscript.destination.id());
            print(" ");
            print(core::Assigner::MOVE_ASSIGNMENT);
            print(" subscript ");
            print(subscript.indexed.id());
            print("[");
            print(subscript.index.id());
            print("];");
        }

        void doVisit(FunctionConstructor const& function_constructor) override
        {
            // todo: Capture could take a list of entries, each entry is name + type + (either value or reference)

            print(function_constructor.destination.id());
            print(" ");
            print(core::Assigner::MOVE_ASSIGNMENT);
            print(" Function::ctor(Signature::ctor(#");
            print(function_constructor.name);
            print(", [");

            for (size_t const index :
                 std::views::iota(size_t {0}, function_constructor.parameters.size()))
            {
                print("(");
                print(function_constructor.parameters[index]->type.id());
                print(", ");
                print(function_constructor.parameters[index]->identifier);
                print(")");
                if (index + 1 < function_constructor.parameters.size()) print(", ");
            }

            print("]), ");
            print(function_constructor.return_type.id());
            print("), flow ");
            print(function_constructor.body->id());
            print(";");

            nested_flows_to_print_.push(function_constructor.body.get());
        }

        void doVisit(Constant const& constant) override
        {
            print(constant.destination.id());
            print(" ");
            print(core::Assigner::COPY_ASSIGNMENT);
            print(" ");
            print(constant.value->toString());
            print(";");
        }

        void doVisit(Default const& default_value) override
        {
            print(default_value.destination.id());
            print(" ");
            print(core::Assigner::COPY_ASSIGNMENT);
            print(" default ( ");
            print(default_value.type.id());
            print(");");
        }

        void doVisit(CurrentScope const& current_scope) override
        {
            print(current_scope.destination.id());
            print(" ");
            print(core::Assigner::COPY_ASSIGNMENT);
            print(" scope;");
        }

        void doVisit(
            GetUnaryOperatorFunctionIdentifier const&
                get_unary_operator_function_identifier
        ) override
        {
            print(get_unary_operator_function_identifier.destination.id());
            print(" ");
            print(core::Assigner::MOVE_ASSIGNMENT);
            print(" get_unary_op_fn_id ");
            print(get_unary_operator_function_identifier.op.toString());
            print(" (");
            print(get_unary_operator_function_identifier.type.id());
            print(");");
        }

        void doVisit(
            GetBinaryOperatorFunctionIdentifier const&
                get_binary_operator_function_identifier
        ) override
        {
            print(get_binary_operator_function_identifier.destination.id());
            print(" ");
            print(core::Assigner::MOVE_ASSIGNMENT);
            print(" get_binary_op_fn_id ");
            print(get_binary_operator_function_identifier.op.toString());
            print(" (");
            print(get_binary_operator_function_identifier.left_type.id());
            print(", ");
            print(get_binary_operator_function_identifier.right_type.id());
            print(");");
        }

        void doVisit(TypeOf const& type_of) override
        {
            print(type_of.destination.id());
            print(" ");
            print(core::Assigner::MOVE_ASSIGNMENT);
            print(" typeof( ");

            for (size_t const index : std::views::iota(size_t {0}, type_of.values.size()))
            {
                print(type_of.values[index].get().id());
                if (index + 1 < type_of.values.size()) print(", ");
            }

            print(");");
        }

        void doVisit(ArrayTypeConstructor const& create_array_type) override
        {
            print(create_array_type.destination.id());
            print(" ");
            print(core::Assigner::MOVE_ASSIGNMENT);
            print(" [");
            print(create_array_type.element_type.id());
            print("; ");
            print(create_array_type.length.id());
            print("];");
        }

        void doVisit(ArrayConstructor const& array_constructor) override
        {
            print(array_constructor.destination.id());
            print(" ");
            print(core::Assigner::MOVE_ASSIGNMENT);
            print(" [");

            if (array_constructor.element_type != nullptr)
            {
                print(array_constructor.element_type->id());
                print(" | ");
            }

            for (size_t const index :
                 std::views::iota(size_t {0}, array_constructor.elements.size()))
            {
                print(array_constructor.elements[index].get().id());
                if (index + 1 < array_constructor.elements.size()) print(", ");
            }

            print("];");
        }

        void doVisit(OrderedScopeEnter const&) override
        {
            print("scope enter");
        }

        void doVisit(OrderedScopeExit const&) override
        {
            print("scope exit");
        }

        void doVisit(SetReturnValue const& set_return_value) override
        {
            print("return ");
            print(core::Assigner::MOVE_ASSIGNMENT);
            print(" ");
            print(set_return_value.value.id());
            print(";");
        }

        void doVisit(SwitchCase const& switch_case) override
        {
            print("(");
            print(std::to_string(switch_case.target.id));
            print(") on ");

            if (switch_case.pattern != nullptr)
            {
                print(switch_case.pattern->id());
            }
            else
            {
                print("any");
            }
        }

        void doVisit(Parameter const& parameter) override
        {
            print("(");
            print(parameter.type.id());
            print(", ");
            print(parameter.identifier);
            print(")");
        }

      private:
        size_t                          flow_depth_ = 0;
        std::queue<Flow const*>         nested_flows_to_print_;
        std::unordered_set<Flow const*> printed_flows_;
    };

    explicit Implementation(std::ostream& out) : out_(out) {}

    template<typename T>
    void print(T const& node) const
    {
        utility::Owned<BBT> bbt = utility::makeOwned<BBT>(out_);
        bbt->visit(node);
    }

  private:
    std::ostream& out_;
};

ance::bbt::Printer::Printer(std::ostream& out)
    : implementation_(utility::makeOwned<Implementation>(out))
{}
ance::bbt::Printer::~Printer() = default;

void ance::bbt::Printer::print(Flows const& flows) const
{
    implementation_->print(flows);
}

void ance::bbt::Printer::print(Flow const& flow) const
{
    implementation_->print(flow);
}

void ance::bbt::Printer::print(BasicBlock const& block) const
{
    implementation_->print(block);
}
