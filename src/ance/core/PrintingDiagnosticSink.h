#ifndef ANCE_CORE_PRINTING_DIAGNOSTIC_SINK_H
#define ANCE_CORE_PRINTING_DIAGNOSTIC_SINK_H

#include <iosfwd>

#include "ance/utility/Owners.h"

#include "ance/core/Diagnostic.h"

namespace ance::sources
{
    class SourceTree;
}

namespace ance::core
{
    /// Formats diagnostics as strings and prints them to an output stream with styling for human readers.
    class PrintingDiagnosticSink final : public DiagnosticSink
    {
      public:
        PrintingDiagnosticSink(
            sources::SourceTree& source_tree,
            std::ostream&        out,
            bool                 color_enabled
        );

        /// Print diagnostics without source excerpts.
        PrintingDiagnosticSink(std::ostream& out, bool color_enabled);

        ~PrintingDiagnosticSink() override;

        void receiveDiagnostic(Diagnostic const& diagnostic) override;
        void receiveSummary(DiagnosticSummary const& summary) override;

      private:
        struct Implementation;
        utility::Owned<Implementation> implementation_;
    };
}

#endif
