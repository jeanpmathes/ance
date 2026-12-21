#ifndef TREE_EMITTER_H
#define TREE_EMITTER_H

#include <string>

#include "generator/tree/Conversion.h"
#include "generator/tree/Model.h"

namespace tree
{
    void emitHeader(Model const& model, std::ostream& output);
    void emitSource(
        Model const&       model,
        std::string const& include_path,
        std::ostream&      output
    );
    void emitConverter(Conversion const& conversion, std::ostream& output);
}

#endif
