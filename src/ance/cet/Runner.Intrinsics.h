#ifndef ANCE_CET_RUNNER_INTRINSICS_H
#define ANCE_CET_RUNNER_INTRINSICS_H

#include <cassert>
#include <concepts>
#include <filesystem>
#include <functional>
#include <span>
#include <variant>

#include "ance/utility/Owners.h"

#include "ance/core/Location.h"

#include "ance/bbt/Value.h"

#include "ance/bbt/intrinsics/Operation.h"

#include "ance/cet/Scope.h"

namespace ance::sources
{
    class SourceTree;
}

namespace ance::core
{
    class Reporter;
}

namespace ance::bbt
{
    class Signature;
    class Type;
    class TypeContext;
}

namespace ance::cet::execution
{
    /// A resolution which could not be completed, resulting in the run point being pending.
    struct PendingResolution
    {
        core::Identifier                                       identifier;
        std::variant<FindResult::NotFound, FindResult::Erased> reason;
    };

    /// Shorthand to indicate that an intrinsic execution failed and should be aborted.
    struct Abort
    {
    };

    /// The result of an intrinsic execution. It can:
    /// - contain the result of a successfully completed execution,
    /// - indicate that the execution failed and was aborted, or
    /// - indicate that the execution is pending due to an incomplete resolution.
    template<typename Returned>
    class Result
    {
      public:
        template<typename Produced>
            requires std::
                convertible_to<utility::Shared<Produced>, utility::Shared<Returned const>>
            explicit(false) Result(
                utility::Shared<Produced> value
            ) // NOLINT(google-explicit-constructor)
            : state_(utility::Shared<Returned const>(std::move(value)))
        {}

        explicit(false) Result(PendingResolution pending)
            : state_(std::move(pending)) {} // NOLINT(google-explicit-constructor)

        explicit(false) Result(Abort)
            : state_(Abort {}) {} // NOLINT(google-explicit-constructor)

        template<typename Other>
            requires(!std::same_as<Other, Returned>)
                 && std::convertible_to<
                        utility::Shared<Other const>,
                        utility::Shared<Returned const>>
        explicit(false) Result(Result<Other> other) // NOLINT(google-explicit-constructor)
            : state_(
                  std::visit(
                      []<typename State>(State&& state)
                          -> std::variant<
                              utility::Shared<Returned const>,
                              PendingResolution,
                              Abort> {
                          if constexpr (
                              std::same_as<
                                  std::remove_cvref_t<State>,
                                  utility::Shared<Other const>>
                          )
                              return utility::Shared<Returned const>(
                                  std::forward<State>(state)
                              );
                          else return std::forward<State>(state);
                      },
                      std::move(other.state_)
                  )
              )
        {}

        [[nodiscard]] bool isPending() const
        {
            return std::holds_alternative<PendingResolution>(state_);
        }

        [[nodiscard]] bool isFailed() const
        {
            return std::holds_alternative<Abort>(state_);
        }

        [[nodiscard]] PendingResolution const& getPending() const
        {
            assert(isPending());
            return std::get<PendingResolution>(state_);
        }

        [[nodiscard]] utility::Shared<Returned const> getResult() const
        {
            assert(!isPending() && !isFailed());
            return std::get<utility::Shared<Returned const>>(state_);
        }

      private:
        template<typename Other>
        friend class Result;

        std::variant<utility::Shared<Returned const>, PendingResolution, Abort> state_;
    };

    /// The intrinsics execution environment.
    class Intrinsics final
    {
      public:
        Intrinsics(
            sources::SourceTree&                              source_tree,
            bbt::TypeContext&                                 type_context,
            std::function<void(std::filesystem::path const&)> include,
            std::function<bool(
                bbt::Signature const&,
                std::span<std::reference_wrapper<bbt::Type const> const>,
                std::span<core::Location const>,
                core::Location const&
            )>                                                expect_signature
        );

        ~Intrinsics();

        /// Run an intrinsic with the given arguments.
        Result<bbt::Value> run(
            bbt::intrinsics::Operation                        intrinsic,
            utility::List<utility::Shared<bbt::Value const>>& arguments,
            std::span<core::Location const>                   argument_locations,
            core::Location const&                             location,
            core::Reporter&                                   reporter
        );

      private:
        struct Implementation;
        utility::Owned<Implementation> implementation_;
    };
}

#endif
