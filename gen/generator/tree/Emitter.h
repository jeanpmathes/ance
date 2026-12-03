#ifndef TREE_EMITTER_H
#define TREE_EMITTER_H

#include <string>

#include "Model.h"

namespace tree
{
    void emitHeader(Model const& model, std::ostream& output);
    void emitSource(
        Model const&       model,
        std::string const& include_path,
        std::ostream&      output
    );
}

#endif
