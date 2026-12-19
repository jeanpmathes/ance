std::string ance::ast::ErrorDeclaration::displayName() const
{
    return "error";
}

std::string ance::ast::RunnableDeclaration::displayName() const
{
    return "runnable";
}

std::string ance::ast::NameDeclaration::displayName() const
{
    return std::string(identifier.text());
}

std::string ance::ast::FunctionDeclaration::displayName() const
{
    return std::string(identifier.text());
}

bool ance::ast::Statement::isCompound() const
{
    return false;
}

bool ance::ast::Block::isCompound() const
{
    return true;
}
