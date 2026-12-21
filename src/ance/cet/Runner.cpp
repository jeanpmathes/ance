#include "ance/cet/Runner.h"

#include "ance/cet/Runner.Implementation.h"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>

#include "ance/bbt/Segmenter.h"

#include "ance/cet/Diagnostics.h"
#include "ance/cet/Grapher.h"
#include "ance/cet/Node.h"
#include "ance/cet/Printer.h"

struct ance::cet::Runner::Implementation
{
    explicit Implementation(
        sources::SourceTree& source_tree,
        core::Reporter&      reporter,
        core::Context&       context,
        Runner&              runner
    )
        : source_tree_(source_tree),
          reporter_(reporter),
          type_context_(runner),
          segmenter_(source_tree, reporter, context, type_context_),
          context_(context),
          bbt_(
              utility::makeOwned<execution::BBT>(
                  source_tree_,
                  reporter_,
                  type_context_,
                  [&](std::filesystem::path const& f) { return readUnorderedFile(f); }
              )
          )
    {}

    bool run(execution::BBT& bbt)
    {
        reporter_.trace(diagnostics::RunnerRunEnter, core::Location::project())
            << "enter run";

        while (bbt.hasExecutableRunPoints())
        {
            bool progress = false;

            for (auto iterator = bbt.getRunPointBegin();
                 iterator != bbt.getRunPointEnd();)
            {
                execution::RunPoint& run_point = *iterator;

                if (run_point.isExecuting())
                {
                    iterator = std::next(iterator);

                    continue;
                }

                execution::ExecutionResult const result = bbt.execute(run_point);

                if (result == execution::ExecutionResult::Completed)
                {
                    iterator = bbt.removeRunPoint(iterator);
                    progress = true;

                    continue;
                }

                if (result == execution::ExecutionResult::Pending)
                {
                    iterator = std::next(iterator);

                    continue;
                }

                if (result == execution::ExecutionResult::Yield)
                {
                    progress = true;

                    // It is intentional that we do not advance the iterator here, as the run point should be re-entered immediately.
                    // A yield generally indicates that a function is being called, which means that progress is being made.

                    continue;
                }

                if (result == execution::ExecutionResult::Error)
                {
                    reporter_.trace(
                        diagnostics::RunnerRunExitError,
                        core::Location::project()
                    ) << "exit run {status=error}";

                    return false;
                }
            }

            if (!progress && bbt.hasExecutableRunPoints())
            {
                bbt.reportBlockers();

                reporter_.trace(
                    diagnostics::RunnerRunExitBlocked,
                    core::Location::project()
                ) << "exit run {status=blocked}";

                return false;
            }
        }

        reporter_.trace(diagnostics::RunnerRunExitComplete, core::Location::project())
            << "exit run {status=complete}";

        return true;
    }

    utility::Optional<utility::Owned<Unit>> runProjectFile(
        std::filesystem::path const& file
    )
    {
        reporter_.trace(diagnostics::RunnerProjectEnter, core::Location::nowhere())
            << "run project file enter {file='" << file.string() << "'}";

        utility::Optional<utility::Owned<bbt::Flow>> flow =
            segmenter_.segmentOrderedFile(file);
        if (!flow.hasValue())
        {
            reporter_.trace(
                diagnostics::RunnerProjectExitNoSegment,
                core::Location::nowhere()
            ) << "run project file exit {file='"
              << file.string() << "', status=no-segment}";

            return std::nullopt;
        }

        bbt_->schedule(
            utility::Shared<bbt::Flow const>(
                *utility::Owned<bbt::Flow>::release(std::move(*flow))
            ),
            std::nullopt,
            nullptr
        );

        bool const ok = run(*bbt_);

        if (!ok)
        {
            reporter_.trace(
                diagnostics::RunnerProjectExitFailRun,
                core::Location::nowhere()
            ) << "run project file exit {file='"
              << file.string() << "', status=fail-run}";

            return std::nullopt;
        }

        utility::Owned<Unit> unit = utility::makeOwned<Unit>(core::Location::project());

        context_.print<Printer>(*unit, "cet", file);
        context_.graph<Grapher>(*unit, "cet", file);

        if (reporter_.isFailed())
        {
            reporter_.trace(
                diagnostics::RunnerProjectExitFailValidate,
                core::Location::nowhere()
            ) << "run project file exit {file='"
              << file.string() << "', status=fail-validate}";

            return std::nullopt;
        }

        return unit;
    }

    utility::Optional<utility::Owned<bbt::Flows>> readUnorderedFile(
        std::filesystem::path const& file
    )
    {
        return segmenter_.segmentUnorderedFile(file);
    }

    void declareCoreVariable(
        core::Identifier const&           name,
        utility::Shared<bbt::Value const> value
    )
    {
        bbt_->declareCoreVariable(name, value);
    }

    utility::Shared<bbt::Value const> getCoreVariableValue(core::Identifier const& name)
    {
        return bbt_->getCoreVariableValue(name);
    }

    void declareCore(std::string const& code, std::string const& id)
    {
        reporter_.trace(diagnostics::RunnerCoreEnter, core::Location::nowhere())
            << "declare core enter {id=" << id << "}";

        utility::Optional<utility::Owned<bbt::Flow>> flow =
            segmenter_.segmentDeclaration(code, id);

        if (!flow.hasValue())
        {
            reporter_.trace(
                diagnostics::RunnerCoreExitNoSegment,
                core::Location::nowhere()
            ) << "declare core exit {id="
              << id << ", status=no-segment}";

            throw std::runtime_error("Failed to parse embedded core declaration");
        }

        bbt_->scheduleCore(std::move(flow.value()));

        reporter_.trace(diagnostics::RunnerCoreExitOk, core::Location::nowhere())
            << "declare core exit {id=" << id << ", status=ok}";
    }

    bbt::TypeContext& getTypeContext()
    {
        return type_context_;
    }

  private:
    sources::SourceTree& source_tree_;
    core::Reporter&      reporter_;
    bbt::TypeContext     type_context_;
    bbt::Segmenter       segmenter_;
    core::Context&       context_;

    utility::Owned<execution::BBT> bbt_;
};

ance::cet::Runner::Runner(
    sources::SourceTree& source_tree,
    core::Reporter&      reporter,
    core::Context&       context
)
    : implementation_(
          utility::makeOwned<Implementation>(source_tree, reporter, context, *this)
      )
{}

ance::cet::Runner::~Runner() = default;

void ance::cet::Runner::declareCoreVariable(
    core::Identifier const&           name,
    utility::Shared<bbt::Value const> value
)
{
    return implementation_->declareCoreVariable(name, std::move(value));
}

ance::utility::Shared<ance::bbt::Value const> ance::cet::Runner::getCoreVariableValue(
    core::Identifier const& name
)
{
    return implementation_->getCoreVariableValue(name);
}

void ance::cet::Runner::declareCore(std::string const& code, std::string const& id)
{
    return implementation_->declareCore(code, id);
}

ance::utility::Optional<ance::utility::Owned<ance::cet::Unit>> ance::cet::Runner::
    runProjectFile(std::filesystem::path const& file)
{
    return implementation_->runProjectFile(file);
}

ance::bbt::TypeContext& ance::cet::Runner::types()
{
    return implementation_->getTypeContext();
}
