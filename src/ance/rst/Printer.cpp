#include "ance/rst/Printer.h"

#include "ance/ast/Printer.h"

#include "ance/rst/AstConverter.h"

struct ance::rst::Printer::Implementation
{
    explicit Implementation(std::ostream& out) : printer_(out) {}

    template<typename T>
    void print(T const& node) const
    {
        AstConverter converter;
        auto const   converted = converter.visit(node);

        printer_.print(*converted);
    }

  private:
    ast::Printer printer_;
};

ance::rst::Printer::Printer(std::ostream& out)
    : implementation_(utility::makeOwned<Implementation>(out))
{}
ance::rst::Printer::~Printer() = default;

void ance::rst::Printer::print(File const& file) const
{
    implementation_->print(file);
}

void ance::rst::Printer::print(Declaration const& declaration) const
{
    implementation_->print(declaration);
}

void ance::rst::Printer::print(Statement const& statement) const
{
    implementation_->print(statement);
}
