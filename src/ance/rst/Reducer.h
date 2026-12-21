#ifndef ANCE_RST_REDUCER_H
#define ANCE_RST_REDUCER_H

#include <filesystem>

#include "ance/utility/Owners.h"

#include "ance/core/Context.h"
#include "ance/core/Reporter.h"

namespace ance::sources
{
    class SourceTree;
}

/// The reduced syntax tree (RST) namespace.
/// The RST is similar to the AST, but without syntactic sugar.
namespace ance::rst
{
    struct Declaration;
    struct File;
    struct Statement;

    /// \brief Reduces ASTs into RSTs.
    ///
    /// Reduces a provided abstract syntax tree (AST) into a reduced syntax tree (RST).
    /// This removes all syntactic sugar.
    /// The transformation itself is purely syntactical.
    class Reducer
    {
      public:
        Reducer(
            sources::SourceTree& source_tree,
            core::Reporter&      reporter,
            core::Context&       context
        );
        ~Reducer();

        /// Reduce an ordered scope in a file, removing syntactic sugar.
        /// \param file The path to the file to reduce.
        /// \return The reduced statement.
        utility::Optional<utility::Owned<Statement>> reduceOrderedFile(
            std::filesystem::path const& file
        );

        /// Reduce an unordered scope in a file, removing syntactic sugar.
        /// \param file The path to the file to reduce.
        /// \return The reduced file.
        utility::Optional<utility::Owned<File>> reduceUnorderedFile(
            std::filesystem::path const& file
        );

        /// Reduce a piece of core code containing a single declaration, removing syntactic sugar.
        /// \param code The code to reduce.
        /// \param id An identifier of the declaration.
        /// \return The reduced declaration.
        utility::Optional<utility::Owned<Declaration>> reduceDeclaration(
            std::string const& code,
            std::string const& id
        );

      private:
        struct Implementation;
        utility::Owned<Implementation> implementation_;
    };
}

#endif
