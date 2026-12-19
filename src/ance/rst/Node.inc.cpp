std::string ance::rst::RunnableDeclaration::displayName() const
{
    return "runnable";
}

std::string ance::rst::NameDeclaration::displayName() const
{
    return std::string(identifier.text());
}

bool ance::rst::Statement::isCompound() const
{
    return false;
}

bool ance::rst::Block::isCompound() const
{
    return true;
}
