#include "ance/core/Reporter.h"

#include <cassert>
#include <utility>

ance::core::Reporter::Annotation::Annotation(Location const& location)
    : location_(location)
{}

ance::core::Location const& ance::core::Reporter::Annotation::location() const
{
    return location_;
}

ance::core::Reporter::MessageBuilder::MessageBuilder(
    Reporter&                   reporter,
    DiagnosticLevel const       level,
    DiagnosticDefinition const& definition,
    Location const&             location,
    bool const                  enabled
)
    : reporter_(&reporter),
      level_(level),
      id_(definition.id)
{
    if (enabled) annotations_.emplace_back(location);
}

ance::core::Reporter::MessageBuilder::MessageBuilder(MessageBuilder&& other) noexcept
    : reporter_(other.reporter_),
      level_(other.level_),
      id_(std::move(other.id_)),
      annotations_(std::move(other.annotations_))
{
    other.reporter_ = nullptr;
}

ance::core::Reporter::MessageBuilder& ance::core::Reporter::MessageBuilder::operator=(
    MessageBuilder&& other
) noexcept
{
    if (this == &other) return *this;

    reporter_    = other.reporter_;
    level_       = other.level_;
    id_          = std::move(other.id_);
    annotations_ = std::move(other.annotations_);

    other.reporter_ = nullptr;

    return *this;
}

ance::core::Reporter::MessageBuilder::~MessageBuilder()
{
    if (reporter_ != nullptr && !annotations_.empty())
    {
        Diagnostic diagnostic {.id = std::move(id_), .level = level_, .annotations = {}};
        diagnostic.annotations.reserve(annotations_.size());

        for (auto& entry : annotations_)
        {
            entry.annotation.message = entry.message.str();
            if (entry.writing_label) entry.annotation.label = entry.label.str();
            diagnostic.annotations.push_back(std::move(entry.annotation));
        }

        reporter_->emit(diagnostic);
    }
}

ance::core::Reporter::MessageBuilder& ance::core::Reporter::MessageBuilder::operator<<(
    Annotation const& annotation
)
{
    if (reporter_ != nullptr && !annotations_.empty())
    {
        annotations_.emplace_back(annotation.location());
    }

    return *this;
}

ance::core::Reporter::MessageBuilder& ance::core::Reporter::MessageBuilder::operator<<(
    Label
)
{
    if (!annotations_.empty())
    {
        assert(annotations_.size() == 1 && "Label describes the primary annotation");

        auto& entry         = annotations_.back();
        entry.writing_label = true;
    }

    return *this;
}

ance::core::Reporter::Reporter(DiagnosticSink& sink, Options const& options)
    : sink_(sink),
      options_(options)
{}

ance::core::Reporter::MessageBuilder ance::core::Reporter::trace(
    DiagnosticDefinition const& definition,
    Location const&             location
)
{
    return beginReport(DiagnosticLevel::TRACE, definition, location);
}

ance::core::Reporter::MessageBuilder ance::core::Reporter::info(
    DiagnosticDefinition const& definition,
    Location const&             location
)
{
    return beginReport(DiagnosticLevel::INFO, definition, location);
}

ance::core::Reporter::MessageBuilder ance::core::Reporter::warning(
    DiagnosticDefinition const& definition,
    Location const&             location
)
{
    return beginReport(DiagnosticLevel::WARNING, definition, location);
}

ance::core::Reporter::MessageBuilder ance::core::Reporter::error(
    DiagnosticDefinition const& definition,
    Location const&             location
)
{
    return beginReport(DiagnosticLevel::ERROR, definition, location);
}

void ance::core::Reporter::report()
{
    sink_.receiveSummary(
        {.errors = error_count_, .warnings = warning_count_, .failed = isFailed()}
    );
    error_count_   = 0;
    warning_count_ = 0;
}

bool ance::core::Reporter::isFailed() const
{
    return error_count_ > 0 || (options_.warning_as_error && warning_count_ > 0);
}

size_t ance::core::Reporter::errorCount() const
{
    return error_count_;
}

size_t ance::core::Reporter::warningCount() const
{
    return warning_count_;
}

bool ance::core::Reporter::isTraceEnabled() const
{
    return options_.trace_enabled;
}

void ance::core::Reporter::emit(Diagnostic const& diagnostic)
{
    if (diagnostic.level == DiagnosticLevel::TRACE && !isTraceEnabled()) return;

    if (diagnostic.level == DiagnosticLevel::ERROR) error_count_ += 1;
    if (diagnostic.level == DiagnosticLevel::WARNING) warning_count_ += 1;

    sink_.receiveDiagnostic(diagnostic);
}

ance::core::Reporter::MessageBuilder ance::core::Reporter::beginReport(
    DiagnosticLevel const       level,
    DiagnosticDefinition const& definition,
    Location const&             location
)
{
    return {
        *this,
        level,
        definition,
        location,
        level != DiagnosticLevel::TRACE || isTraceEnabled()
    };
}
