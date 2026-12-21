#include "ance/bbt/Segmenter.h"

#include "ance/bbt/Segmenter.Implementation.h"

#include "ance/rst/Reducer.h"

#include "ance/bbt/Diagnostics.h"
#include "ance/bbt/Grapher.h"
#include "ance/bbt/Printer.h"

struct ance::bbt::Segmenter::Implementation
{
    explicit Implementation(
        sources::SourceTree& source_tree,
        core::Reporter&      reporter,
        core::Context&       context,
        TypeContext&         type_context
    )
        : source_tree_(source_tree),
          reporter_(reporter),
          reducer_(source_tree, reporter, context),
          context_(context),
          type_context_(type_context)
    {}

    utility::Optional<utility::Owned<Flow>> segmentOrderedFile(
        std::filesystem::path const& file
    ) // todo: reduce duplication with below (templates)
    {
        reporter_.trace(diagnostics::SegmentOrderedFileEnter, core::Location::project())
            << "segment ordered file enter {file='" << file.string() << "'}";

        (void) source_tree_; // todo: use or remove

        utility::Optional<utility::Owned<rst::Statement>> reduced =
            reducer_.reduceOrderedFile(file);
        if (!reduced.hasValue())
        {
            reporter_.trace(
                diagnostics::SegmentOrderedFileExit,
                core::Location::project()
            ) << "segment ordered file exit {file='"
              << file.string() << "', status=no-reduce}";

            return std::nullopt;
        }

        utility::Owned<segmentation::RET> ret = utility::makeOwned<segmentation::RET>(
            reporter_,
            type_context_,
            lambda_counter_
        );

        utility::Owned<Flow> flow = ret->apply(**reduced, false, "Ordered");

        context_.print<Printer>(*flow, "bbt", file);
        context_.graph<Grapher>(*flow, "bbt", file);

        if (reporter_.isFailed())
        {
            reporter_.trace(
                diagnostics::SegmentOrderedFileExit,
                core::Location::project()
            ) << "segment ordered file exit {file='"
              << file.string() << "', status=fail}";

            return std::nullopt;
        }

        reporter_.trace(diagnostics::SegmentOrderedFileExit, core::Location::project())
            << "segment ordered file exit {file='" << file.string() << "', status=ok}";

        return flow;
    }

    utility::Optional<utility::Owned<Flows>> segmentUnorderedFile(
        std::filesystem::path const& file
    )
    {
        reporter_.trace(diagnostics::SegmentUnorderedFileEnter, core::Location::project())
            << "segment unordered file enter {file='" << file.string() << "'}";

        utility::Optional<utility::Owned<rst::File>> reduced =
            reducer_.reduceUnorderedFile(file);
        if (!reduced.hasValue())
        {
            reporter_.trace(
                diagnostics::SegmentUnorderedFileExit,
                core::Location::project()
            ) << "segment unordered file exit {file='"
              << file.string() << "', status=no-reduce}";

            return std::nullopt;
        }

        utility::Owned<segmentation::RET> ret = utility::makeOwned<segmentation::RET>(
            reporter_,
            type_context_,
            lambda_counter_
        );

        utility::Owned<Flows> flows = ret->apply(**reduced);

        context_.print<Printer>(*flows, "bbt", file);
        context_.graph<Grapher>(*flows, "bbt", file);

        if (reporter_.isFailed())
        {
            reporter_.trace(
                diagnostics::SegmentUnorderedFileExit,
                core::Location::project()
            ) << "segment unordered file exit {file='"
              << file.string() << "', status=fail}";

            return std::nullopt;
        }

        reporter_.trace(diagnostics::SegmentUnorderedFileExit, core::Location::project())
            << "segment unordered file exit {file='" << file.string() << "', status=ok}";

        return flows;
    }

    utility::Optional<utility::Owned<Flow>> segmentDeclaration(
        std::string const& code,
        std::string const& id
    )
    {
        reporter_.trace(diagnostics::SegmentDeclarationEnter, core::Location::project())
            << "segment declaration enter {id=" << id << "}";

        utility::Optional<utility::Owned<rst::Declaration>> reduced =
            reducer_.reduceDeclaration(code, id);
        if (!reduced.hasValue())
        {
            reporter_.trace(
                diagnostics::SegmentDeclarationExit,
                core::Location::project()
            ) << "segment declaration exit {id="
              << id << ", status=no-reduce}";

            return std::nullopt;
        }

        utility::Owned<segmentation::RET> ret = utility::makeOwned<segmentation::RET>(
            reporter_,
            type_context_,
            lambda_counter_
        );

        utility::Owned<Flow> flow = ret->apply(**reduced);

        std::filesystem::path path = std::filesystem::path("core") / id;
        context_.print<Printer>(*flow, "bbt", path);
        context_.graph<Grapher>(*flow, "bbt", path);

        if (reporter_.isFailed())
        {
            reporter_.trace(
                diagnostics::SegmentDeclarationExit,
                core::Location::project()
            ) << "segment declaration exit {id="
              << id << ", status=fail}";

            return std::nullopt;
        }

        reporter_.trace(diagnostics::SegmentDeclarationExit, core::Location::project())
            << "segment declaration exit {id=" << id << ", status=ok}";

        return flow;
    }

  private:
    sources::SourceTree& source_tree_;
    core::Reporter&      reporter_;
    rst::Reducer         reducer_;
    core::Context&       context_;
    TypeContext&         type_context_;

    size_t lambda_counter_ = 0;
};

ance::bbt::Segmenter::Segmenter(
    sources::SourceTree& source_tree,
    core::Reporter&      reporter,
    core::Context&       context,
    TypeContext&         type_context
)
    : implementation_(
          utility::makeOwned<Implementation>(source_tree, reporter, context, type_context)
      )
{}

ance::bbt::Segmenter::~Segmenter() = default;

ance::utility::Optional<ance::utility::Owned<ance::bbt::Flow>> ance::bbt::Segmenter::
    segmentOrderedFile(std::filesystem::path const& file)
{
    return implementation_->segmentOrderedFile(file);
}

ance::utility::Optional<ance::utility::Owned<ance::bbt::Flows>> ance::bbt::Segmenter::
    segmentUnorderedFile(std::filesystem::path const& file)
{
    return implementation_->segmentUnorderedFile(file);
}

ance::utility::Optional<ance::utility::Owned<ance::bbt::Flow>> ance::bbt::Segmenter::
    segmentDeclaration(std::string const& code, std::string const& id)
{
    return implementation_->segmentDeclaration(code, id);
}
