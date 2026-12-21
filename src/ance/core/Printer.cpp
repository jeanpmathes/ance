#include "ance/core/Printer.h"

#include "ance/core/Intrinsic.h"

ance::core::Printer::Printer(std::ostream& out) : out_(out) {}

ance::core::Printer::~Printer() = default;

void ance::core::Printer::print(std::string const& text)
{
    indent();
    out_ << text;
}

// todo: maybe just make it generic with concept for when << is defined

void ance::core::Printer::print(char const* text)
{
    indent();
    out_ << text;
}

void ance::core::Printer::print(Identifier const& identifier)
{
    indent();

    // By default, identifier adds quotes to the text which we do not want here.
    out_ << identifier.text();
}

void ance::core::Printer::print(AccessModifier const access_modifier)
{
    indent();
    out_ << access_modifier.toString(); // todo: access modifier should provide operator<<
}

void ance::core::Printer::print(ExecutionModifier const execution_modifier)
{
    indent();
    out_ << execution_modifier
                .toString(); // todo: execution modifier should provide operator<<
}

void ance::core::Printer::print(UnaryOperator const unary_operator)
{
    indent();
    out_ << unary_operator.toString(); // todo: unary operator should provide operator<<
}

void ance::core::Printer::print(BinaryOperator const binary_operator)
{
    indent();
    out_ << binary_operator.toString(); // todo: binary operator should provide operator<<
}

void ance::core::Printer::print(Assigner const assigner)
{
    indent();
    out_ << assigner.getSymbol(); // todo: assigner should provide operator<<
}

void ance::core::Printer::print(Precision const precision)
{
    indent();
    out_ << precision.getSuffix(); // todo: precision should provide operator<<
}

void ance::core::Printer::print(Intrinsic const intrinsic)
{
    indent();
    out_ << intrinsic.toString(); // todo: intrinsic should provide operator<<
}

void ance::core::Printer::line()
{
    indent();
    out_ << std::endl;
    in_new_line_ = true;
}

void ance::core::Printer::enter()
{
    indent_level_++;
}

void ance::core::Printer::exit()
{
    indent_level_--;
}

void ance::core::Printer::indent()
{
    if (in_new_line_)
    {
        out_ << std::string(indent_level_ * 4, ' ');
        in_new_line_ = false;
    }
}
