#include "ance/rst/Reducer.h"

#include "ance/rst/Reducer.Implementation.h"

#include <variant>

#include "ance/ast/Parser.h"

#include "ance/rst/Diagnostics.h"
#include "ance/rst/Printer.h"

struct ance::rst::Reducer::Implementation
{
    explicit Implementation(
        sources::SourceTree& source_tree,
        core::Reporter&      reporter,
        core::Context&       context
    )
        : source_tree_(source_tree),
          reporter_(reporter),
          parser_(source_tree, reporter, context),
          context_(context)
    {}

    utility::Optional<utility::Owned<Statement>> reduceOrderedFile(
        std::filesystem::path const& file
    ) // todo: reduce duplication with below (template)
    {
        reporter_.trace(diagnostics::ReduceFileEnter, core::Location::nowhere())
            << "reduce ordered file enter {file='" << file.string() << "'}";

        (void) source_tree_; //todo: use or remove

        utility::Optional<utility::Owned<ast::Statement>> parsed =
            parser_.parseOrderedFile(file);

        if (!parsed.hasValue())
        {
            reporter_.trace(diagnostics::ReduceFileExit, core::Location::nowhere())
                << "reduce ordered file exit {file='" << file.string()
                << "', status=no-parse}";

            return std::nullopt;
        }

        utility::Owned<reduction::AST> ast =
            utility::makeOwned<reduction::AST>(reporter_);
        reduction::Statements statements = reduction::toStatements(ast->reduce(**parsed));

        auto block =
            utility::makeOwned<Block>(std::move(statements), parsed.value()->location);

        context_.print<Printer>(*block, "rst", file);

        if (reporter_.isFailed())
        {
            reporter_.trace(diagnostics::ReduceFileExit, core::Location::nowhere())
                << "reduce ordered file exit {file='" << file.string()
                << "', status=fail}";

            return std::nullopt;
        }

        reporter_.trace(diagnostics::ReduceFileExit, core::Location::nowhere())
            << "reduce ordered file exit {file='" << file.string() << "', status=ok}";

        return block;
    }

    utility::Optional<utility::Owned<File>> reduceUnorderedFile(
        std::filesystem::path const& file
    )
    {
        reporter_.trace(diagnostics::ReduceFileEnter, core::Location::nowhere())
            << "reduce unordered file enter {file='" << file.string() << "'}";

        utility::Optional<utility::Owned<ast::File>> parsed =
            parser_.parseUnorderedFile(file);
        if (!parsed.hasValue())
        {
            reporter_.trace(diagnostics::ReduceFileExit, core::Location::nowhere())
                << "reduce unordered file exit {file='" << file.string()
                << "', status=no-parse}";

            return std::nullopt;
        }

        utility::Owned<reduction::AST> ast =
            utility::makeOwned<reduction::AST>(reporter_);
        utility::Owned<File> rst = ast->reduce(**parsed);

        context_.print<Printer>(*rst, "rst", file);

        if (reporter_.isFailed())
        {
            reporter_.trace(diagnostics::ReduceFileExit, core::Location::nowhere())
                << "reduce unordered file exit {file='" << file.string()
                << "', status=fail}";

            return std::nullopt;
        }

        reporter_.trace(diagnostics::ReduceFileExit, core::Location::nowhere())
            << "reduce unordered file exit {file='" << file.string() << "', status=ok}";

        return rst;
    }

    utility::Optional<utility::Owned<Declaration>> reduceDeclaration(
        std::string const& code,
        std::string const& id
    )
    {
        reporter_.trace(diagnostics::ReduceDeclarationEnter, core::Location::nowhere())
            << "reduce declaration enter {id=" << id << ", code_size=" << code.size()
            << "}";

        utility::Optional<utility::Owned<ast::Declaration>> parsed =
            parser_.parseDeclaration(code, id);
        if (!parsed.hasValue())
        {
            reporter_.trace(diagnostics::ReduceDeclarationExit, core::Location::nowhere())
                << "reduce declaration exit {id=" << id << ", status=no-parse}";

            return std::nullopt;
        }

        utility::Owned<reduction::AST> ast =
            utility::makeOwned<reduction::AST>(reporter_);
        utility::Owned<Declaration> declaration = ast->reduce(**parsed);

        context_.print<Printer>(*declaration, "rst", std::filesystem::path("core") / id);

        if (reporter_.isFailed())
        {
            reporter_.trace(diagnostics::ReduceDeclarationExit, core::Location::nowhere())
                << "reduce declaration exit {id=" << id << ", status=fail}";

            return std::nullopt;
        }

        reporter_.trace(diagnostics::ReduceDeclarationExit, core::Location::nowhere())
            << "reduce declaration exit {id=" << id << ", status=ok}";

        return declaration;
    }

  private:
    sources::SourceTree& source_tree_;
    core::Reporter&      reporter_;
    ast::Parser          parser_;
    core::Context&       context_;
};

ance::rst::Reducer::Reducer(
    sources::SourceTree& source_tree,
    core::Reporter&      reporter,
    core::Context&       context
)
    : implementation_(utility::makeOwned<Implementation>(source_tree, reporter, context))
{}

ance::rst::Reducer::~Reducer() = default;

ance::utility::Optional<ance::utility::Owned<ance::rst::Statement>> ance::rst::Reducer::
    reduceOrderedFile(std::filesystem::path const& file)
{
    return implementation_->reduceOrderedFile(file);
}

ance::utility::Optional<ance::utility::Owned<ance::rst::File>> ance::rst::Reducer::
    reduceUnorderedFile(std::filesystem::path const& file)
{
    return implementation_->reduceUnorderedFile(file);
}

ance::utility::Optional<ance::utility::Owned<ance::rst::Declaration>> ance::rst::Reducer::
    reduceDeclaration(std::string const& code, std::string const& id)
{
    return implementation_->reduceDeclaration(code, id);
}
