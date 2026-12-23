#include "ance/cet/Runner.Implementation.h"

#include <algorithm>
#include <ranges>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

#include "ance/cet/Diagnostics.h"
#include "ance/cet/Memory.h"
#include "ance/cet/Printer.h"

namespace ance::cet::execution
{
    core::TraceSummary RunnerTraceContext::summarizeBriefly(
        bbt::Temporary const& temporary
    ) const
    {
        core::TraceSummary summary(temporary.id());

        if (!scope.containsTemporary(temporary)) return summary;

        auto const value = scope.getTemporary(temporary).read();
        summary.add("value", value->toString());
        summary.add("type", value->type()->name());

        return summary;
    }

    BBT::BBT(
        sources::SourceTree& source_tree,
        core::Reporter&      reporter,
        bbt::TypeContext&    type_context,
        std::function<
            utility::Optional<utility::Owned<bbt::Flows>>(std::filesystem::path const&)>
            get_flows
    )
        : source_tree_(source_tree),
          reporter_(reporter),
          type_context_(type_context),
          read_flows_(std::move(get_flows)),
          include_([this](std::filesystem::path const& path) {
              utility::Optional<utility::Owned<bbt::Flows>> flows = read_flows_(path);

              if (!flows.hasValue())
              {
                  abort();
                  return;
              }

              scheduleFlows(
                  utility::Shared<bbt::Flows const>(
                      *utility::Owned<bbt::Flows>::release(std::move(*flows))
                  )
              );
          }),
          intrinsics_(
              source_tree_,
              type_context_,
              include_,
              [this](
                  bbt::Signature const& signature,
                  std::span<std::reference_wrapper<bbt::Type const> const> const
                                                        argument_types,
                  std::span<core::Location const> const argument_locations,
                  core::Location const&                 location
              ) {
                  return expectSignature(
                      signature,
                      argument_types,
                      argument_locations,
                      location
                  );
              }
          ),
          core_language_scope_(utility::makeOwned<CoreScope>(type_context)),
          project_scope_(core_language_scope_->addChildScope(
              utility::makeOwned<UnorderedScope>(*core_language_scope_, type_context)
          ))
    {}

    bool BBT::expectType(
        bbt::Type const&      expected,
        bbt::Type const&      actual,
        core::Location const& location
    ) const
    {
        bool ok = true;

        bbt::Type const& actual_dereferenced = deReferenceType(actual);

        if (actual_dereferenced != expected)
        {
            reporter_.error(diagnostics::UnexpectedType, location)
                << "Value of type " << actual_dereferenced.annotated() << " where "
                << expected.annotated() << " is required";
            ok = false;
        }

        return ok;
    }

    bool BBT::expectSignature(
        bbt::Signature const&                                          signature,
        std::span<std::reference_wrapper<bbt::Type const> const> const argument_types,
        std::span<core::Location const> const                          argument_locations,
        core::Location const&                                          location
    ) const
    {
        bool ok = true;

        size_t const arity          = signature.arity();
        size_t const argument_count = argument_types.size();

        if (signature.isVariadic())
        {
            if (argument_count < arity)
            {
                reporter_.error(diagnostics::TooFewArguments, location)
                    << "Call to " << signature.annotated()
                    << " with too few arguments: expected at least " << arity
                    << " but got " << argument_count;
                return false;
            }

            for (size_t const index : std::views::iota(size_t {0}, arity))
            {
                bbt::Type const& parameter_type = *signature.parameters()[index].type;
                bbt::Type const& argument_type  = argument_types[index].get();
                core::Location const& argument_location = argument_locations[index];

                ok &= expectType(parameter_type, argument_type, argument_location);
            }
        }
        else
        {
            if (arity != argument_count)
            {
                reporter_.error(diagnostics::WrongArgumentCount, location)
                    << "Call to " << signature.annotated()
                    << " with wrong number of arguments: expected " << arity
                    << " but got " << argument_count;
                ok = false;
            }

            if (!ok) return false;

            for (size_t const index : std::views::iota(size_t {0}, argument_count))
            {
                bbt::Type const& parameter_type = *signature.parameters()[index].type;
                bbt::Type const& argument_type  = argument_types[index].get();
                core::Location const& argument_location = argument_locations[index];

                ok &= expectType(parameter_type, argument_type, argument_location);
            }
        }

        return ok;
    }

    utility::Shared<bbt::Value const> BBT::deReference(
        utility::Shared<bbt::Value const> value
    )
    {
        while (value->type()->isReference())
        {
            auto const&    reference = value->as<Reference>();
            Address const& address   = reference.address();

            value = address.read();
        }

        return value;
    }

    bbt::Type const& BBT::deReferenceType(bbt::Type const& type)
    {
        bbt::Type const* current = &type;

        while (current->isReference())
        {
            current = current->getConstructingType(0).get();
        }

        return *current;
    }

    utility::Shared<Reference const> BBT::asReference(Memory& memory)
    {
        return (memory.type()->isReference() ? memory.read({}) : memory.access())
            .as<Reference>();
    }

    utility::Optional<utility::Shared<bbt::Type const>> BBT::getCommonType(
        std::span<utility::Shared<bbt::Type const>> types
    )
    {
        if (types.empty()) return std::nullopt;

        { // Check whether all types are the same type.
            utility::Shared<bbt::Type const> common_type = types[0];

            if (!std::ranges::all_of(
                    types | std::views::drop(1),
                    [&common_type](auto const& type) { return *type == *common_type; }
                ))
                return std::nullopt;

            return common_type;
        }

        // todo: also check conversions to find common type
    }

    bool BBT::expectCommonType(
        std::span<utility::Shared<bbt::Type const>>          types,
        utility::Optional<utility::Shared<bbt::Type const>>* common_type,
        core::Location const&                                location
    ) const
    {
        auto result = getCommonType(types);
        if (result.hasValue())
        {
            if (common_type != nullptr) *common_type = result.value();

            return true;
        }

        utility::List<utility::Shared<bbt::Type const>> unique_types;
        unique_types.reserve(types.size());

        for (auto& type : types)
        {
            if (std::ranges::find(unique_types, type) == unique_types.end())
            {
                unique_types.emplace_back(type);
            }
        }

        {
            auto message = reporter_.error(diagnostics::NoCommonType, location);

            message << "Types ";

            for (size_t const index : std::views::iota(size_t {0}, unique_types.size()))
            {
                if (index == unique_types.size() - 1) message << " and ";
                else if (index > 0) message << ", ";
                message << unique_types[index]->annotated();
            }
            message << " have no common type";
        }

        return false;
    }

    Scope& BBT::scope()
    {
        if (state_.current_scope != nullptr)
        {
            return *state_.current_scope;
        }

        return project_scope_;
    }

    void BBT::declareCoreVariable(
        core::Identifier const&           name,
        utility::Shared<bbt::Value const> value
    )
    {
        value = deReference(std::move(value));

        FindResult const result = core_language_scope_->find(name);
        if (result.status == FindResult::Status::FOUND && result.value.hasValue())
        {
            return; // todo: generally, we would want to throw in this case, but for now that is not possible
        }

        utility::Optional<utility::Shared<bbt::Value const>> declared =
            core_language_scope_
                ->declare(name, value->type(), false, core::Location::core(), reporter_);

        if (declared.hasValue())
            (*declared)->as<VariableRef>().value().write(std::move(value));
    }

    utility::Shared<bbt::Value const> BBT::getCoreVariableValue(
        core::Identifier const& name
    )
    {
        FindResult result = core_language_scope_->find(name);

        if (result.status != FindResult::Status::FOUND || !result.value.hasValue())
        {
            throw std::out_of_range(
                "Core variable not found: '" + std::string(name.text()) + "'"
            );
        }

        return deReference(result.value.value()->as<VariableRef>().value().read());
    }

    RunnerTraceContext BBT::traceContext()
    {
        return {.scope = scope()};
    }

    std::string BBT::tracePosition(bool const include_statement_index) const
    {
        std::ostringstream position;

        position << "{block="
                 << (state_.next != nullptr ? std::to_string(state_.next->id) : "null");

        if (include_statement_index)
            position << ", statement_index=" << state_.current_statement_index;

        position << "}";

        return position.str();
    }

    void BBT::preVisit(bbt::Statement const& statement)
    {
        if (!reporter_.isTraceEnabled()) return;

        reporter_.trace(diagnostics::RunStatement, statement.location)
            << "pre-visit statement " << summarize(statement, traceContext()) << " "
            << tracePosition(true);
    }

    void BBT::postVisit(bbt::Statement const& statement)
    {
        if (!reporter_.isTraceEnabled()) return;

        reporter_.trace(diagnostics::RunStatement, statement.location)
            << "post-visit statement " << summarize(statement, traceContext()) << " "
            << tracePosition(true);
    }

    void BBT::preVisit(bbt::Link const& link)
    {
        if (!reporter_.isTraceEnabled()) return;

        reporter_.trace(diagnostics::RunLink, link.location)
            << "pre-visit link " << summarize(link, traceContext()) << " "
            << tracePosition(false);
    }

    void BBT::postVisit(bbt::Link const& link)
    {
        if (!reporter_.isTraceEnabled()) return;

        core::TraceSummary summary = summarize(link, traceContext());

        if (link.kind() == bbt::Link::Kind::RETURN && state_.return_value.hasValue())
            summary.add("return_value", state_.return_value.value()->toString());

        reporter_.trace(diagnostics::RunLink, link.location)
            << "post-visit link " << summary << " " << tracePosition(false);
    }

    void BBT::doVisit(bbt::Flows const&)
    {
        assert(false);
    }

    void BBT::doVisit(bbt::UnorderedScope const&)
    {
        // todo: this is kinda wrong because it does not know in which flow to place the unordered flow
        assert(false); // todo: that is why we need to change this before we use it
    }

    void BBT::doVisit(bbt::Flow const&)
    {
        assert(false);
    }

    void BBT::doVisit(bbt::BasicBlock const& basic_block)
    {
        assert(state_.current_run_point != nullptr);

        size_t const statement_count = basic_block.statements.size();

        while (state_.current_statement_index < statement_count)
        {
            visit(*basic_block.statements[state_.current_statement_index]);

            if (state_.execution_result.hasValue()) return;

            state_.current_statement_index += 1;
        }

        state_.current_statement_index = 0;
        visit(*basic_block.link);
    }

    void BBT::doVisit(bbt::SwitchCase const&)
    {
        // Completely handled in visit(bbt::Switch const&) and therefore empty here.
    }

    void BBT::doVisit(bbt::Parameter const&)
    {
        std::unreachable();
    }
}
