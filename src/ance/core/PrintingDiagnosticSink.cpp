#include "ance/core/PrintingDiagnosticSink.h"

#include <algorithm>
#include <format>
#include <ranges>
#include <utility>
#include <vector>

#include <boost/locale/boundary/index.hpp>
#include <boost/locale/encoding_utf.hpp>
#include <boost/regex/v5/unicode_iterator.hpp>
#include <icu.h>

#include "ance/sources/SourceTree.h"

namespace
{
    namespace ansi
    {
        inline auto ColorSuccess  = "\x1B[32m";
        inline auto ColorError    = "\x1B[31m";
        inline auto ColorWarning  = "\x1B[33m";
        inline auto ColorInfo     = "\x1B[34m";
        inline auto ColorTrace    = "\x1B[36m";
        inline auto ColorCritical = "\x1B[35m";

        inline auto ColorReset = "\x1B[0m";
    }

    namespace text
    {
        size_t estimateWidth(std::u32string_view const& text)
        {
            if (text.empty()) return 0;

            size_t width = 0;

            std::string const utf8_text =
                boost::locale::conv::utf_to_utf<char>(std::u32string(text));

            boost::locale::boundary::segment_index const characters(
                boost::locale::boundary::character,
                utf8_text.cbegin(),
                utf8_text.cend()
            );

            for (auto const& character_segment : characters)
            {
                width += 1;

                std::string const character = character_segment.str();

                boost::u8_to_u32_iterator const code_point_iterator(character.begin());
                boost::u8_to_u32_iterator const code_point_end(character.end());
                if (code_point_iterator == code_point_end) continue;

                char32_t const code_point = *code_point_iterator;
                if (code_point == U'\t')
                {
                    width += 3;
                    continue;
                }

                int const width_type = u_getIntPropertyValue(
                    static_cast<UChar32>(code_point),
                    UCHAR_EAST_ASIAN_WIDTH
                );
                if ((width_type == U_EA_FULLWIDTH) || (width_type == U_EA_WIDE))
                {
                    width += 1;
                }
            }

            return width;
        }
    }
}

struct ance::core::PrintingDiagnosticSink::Implementation
{
    Implementation(
        sources::SourceTree* source_tree,
        std::ostream&        out,
        bool const           color_enabled
    )
        : source_tree_(source_tree),
          out_(out),
          color_enabled_(color_enabled)
    {}

    [[nodiscard]] char const* color(char const* const value) const
    {
        return color_enabled_ ? value : "";
    }

    [[nodiscard]] char const* color(DiagnosticLevel const level) const
    {
        if (!color_enabled_) return "";

        switch (level)
        {
            case DiagnosticLevel::ERROR:
                return color(ansi::ColorError);
            case DiagnosticLevel::WARNING:
                return color(ansi::ColorWarning);
            case DiagnosticLevel::INFO:
                return color(ansi::ColorInfo);
            case DiagnosticLevel::TRACE:
                return color(ansi::ColorTrace);
        }

        return color(ansi::ColorReset);
    }

    struct Excerpt
    {
        size_t              file;
        size_t              first;
        size_t              last;
        std::vector<size_t> annotations;
    };

    static bool isLineVisible(size_t const line, Excerpt const& excerpt)
    {
        return excerpt.last - excerpt.first < 9 || line < excerpt.first + 4
            || line > excerpt.last - 4;
    }

    [[nodiscard]] bool hidesEndpoint(
        Excerpt const&    excerpt,
        Diagnostic const& diagnostic
    ) const
    {
        if (excerpt.annotations.size() == 1) return false;

        return std::ranges::any_of(excerpt.annotations, [&](size_t const index) {
            auto const& location = diagnostic.annotations[index].location;
            auto const  count    = source_tree_->getFile(excerpt.file).lineCount();
            return !isLineVisible(std::min(location.line(), count), excerpt)
                || !isLineVisible(std::min(location.lineEnd(), count), excerpt);
        });
    }

    void printLocation(Location const& location) const
    {
        if (location.isNowhere()) return;

        if (location.isProject() || location.isCore())
        {
            out_ << "  " << location << '\n';
            return;
        }

        if (source_tree_ == nullptr) return;

        auto const& file = source_tree_->getFile(location.fileIndex());
        out_ << "  in " << file.getRelativePath().generic_string();

        if (!location.isFile())
            out_ << ':' << location.line() << ':' << location.column();

        out_ << '\n';
    }

    void printExcerpt(Excerpt const& excerpt, Diagnostic const& diagnostic) const
    {
        auto const&  file          = source_tree_->getFile(excerpt.file);
        size_t const digits        = std::to_string(excerpt.last).size();
        auto const   marker_prefix = std::format(" {0:>{1}} | ", "", digits);

        printLocation(diagnostic.annotations[excerpt.annotations.front()].location);
        out_ << marker_prefix << '\n';

        for (size_t line_number = excerpt.first; line_number <= excerpt.last;
             line_number++)
        {
            if (!isLineVisible(line_number, excerpt))
            {
                out_ << std::format(" {0:>{1}} | ...\n", "", digits);
                line_number = excerpt.last - 4;
                continue;
            }

            auto const     line = file.getLine(line_number);
            std::u32string displayed;
            for (auto const character : line)
            {
                if (character == U'\t') displayed += U"⇥   ";
                else displayed += character;
            }
            out_ << std::format(" {0:>{1}} | ", line_number, digits)
                 << boost::locale::conv::utf_to_utf<char>(displayed) << '\n';

            for (size_t const index : excerpt.annotations)
            {
                auto const& annotation = diagnostic.annotations[index];
                auto const& location   = annotation.location;
                if (line_number < location.line() || line_number > location.lineEnd())
                    continue;

                size_t const first =
                    line_number == location.line() ? location.column() - 1 : 0;
                size_t const last   = line_number == location.lineEnd()
                                        ? location.columnEnd()
                                        : line.size();
                auto const   prefix = line.substr(0, std::min(first, line.size()));
                auto const   marked = line.substr(
                    std::min(first, line.size()),
                    last > first ? last - first : 0
                );
                auto const start = text::estimateWidth(prefix)
                                 + (first > line.size() ? first - line.size() : 0);
                auto const length = std::max(
                    1uz,
                    text::estimateWidth(marked)
                        + (last > std::max(first, line.size())
                               ? last - std::max(first, line.size())
                               : 0)
                );
                auto const level = index == 0 ? diagnostic.level : DiagnosticLevel::INFO;

                out_ << marker_prefix << std::string(start, ' ') << color(level)
                     << std::string(length, '~') << color(ansi::ColorReset);
                if (line_number == std::min(location.lineEnd(), file.lineCount()))
                {
                    std::string const& label =
                        index == 0 ? annotation.label.value_or("") : annotation.message;
                    if (!label.empty()) out_ << ' ' << label;
                }
                out_ << '\n';
            }
        }

        for (size_t const index : excerpt.annotations)
        {
            auto const& annotation = diagnostic.annotations[index];
            if (annotation.location.line() <= file.lineCount()) continue;
            auto const label =
                index == 0 ? annotation.label.value_or("") : annotation.message;
            if (!label.empty()) out_ << "  " << label << '\n';
        }

        out_ << '\n';
    }

    void receiveSummary(DiagnosticSummary const& summary) const
    {
        if (summary.failed)
        {
            out_ << "ance: ";

            if (summary.errors > 0)
            {
                out_ << color(ansi::ColorError) << summary.errors << " error"
                     << (summary.errors > 1 ? "s" : "") << color(ansi::ColorReset);
            }
            else
            {
                out_ << "0 errors";
            }

            out_ << ", ";

            if (summary.warnings > 0)
            {
                out_ << color(ansi::ColorWarning) << summary.warnings << " warning"
                     << (summary.warnings > 1 ? "s" : "") << color(ansi::ColorReset);
            }
            else
            {
                out_ << "0 warnings";
            }

            out_ << std::endl;

            out_ << "ance: " << color(ansi::ColorError) << "Failed"
                 << color(ansi::ColorReset);

            if (summary.errors == 0) out_ << " (by warning)";

            out_ << std::endl;
        }
        else
        {
            if (summary.warnings > 0)
            {
                out_ << "ance: " << color(ansi::ColorWarning) << summary.warnings
                     << " warning" << (summary.warnings > 1 ? "s" : "")
                     << color(ansi::ColorReset) << std::endl;
            }

            out_ << "ance: " << color(ansi::ColorSuccess) << "Success"
                 << color(ansi::ColorReset) << std::endl;
        }
    }

    void receiveDiagnostic(Diagnostic const& diagnostic) const;

  private:
    sources::SourceTree* source_tree_;
    std::ostream&        out_;
    bool                 color_enabled_;
};

void ance::core::PrintingDiagnosticSink::Implementation::receiveDiagnostic(
    Diagnostic const& diagnostic
) const
{
    out_ << "ance: " << color(diagnostic.level);

    switch (diagnostic.level)
    {
        case DiagnosticLevel::ERROR:
            out_ << "error";
            break;
        case DiagnosticLevel::WARNING:
            out_ << "warning";
            break;
        case DiagnosticLevel::INFO:
            out_ << "info";
            break;
        case DiagnosticLevel::TRACE:
            out_ << "trace";
            break;
    }

    out_ << color(ansi::ColorReset) << " [" << diagnostic.id << "]: ";
    if (!diagnostic.annotations.empty()) out_ << diagnostic.annotations.front().message;
    out_ << '\n';

    std::vector<Excerpt> excerpts;
    for (size_t index = 0; index < diagnostic.annotations.size(); index++)
    {
        auto const&  annotation = diagnostic.annotations[index];
        auto const&  location   = annotation.location;
        bool const   source     = source_tree_ != nullptr && location.line() > 0;
        size_t const count =
            source ? source_tree_->getFile(location.fileIndex()).lineCount() : 0;

        if (!source || count == 0 || location.line() > count + 1) continue;

        Excerpt excerpt {
            .file  = location.fileIndex(),
            .first = location.line() > 1 ? location.line() - 1 : 1,
            .last  = std::min(
                count,
                location.lineEnd() < count ? location.lineEnd() + 1 : count
            ),
            .annotations = {index}
        };

        for (size_t previous = 0; previous < excerpts.size();)
        {
            auto const& existing = excerpts[previous];
            if (existing.file != excerpt.file || existing.first > excerpt.last + 1
                || excerpt.first > existing.last + 1)
            {
                previous += 1;
                continue;
            }

            Excerpt merged = excerpt;
            merged.first   = std::min(merged.first, existing.first);
            merged.last    = std::max(merged.last, existing.last);
            merged.annotations.insert(
                merged.annotations.end(),
                existing.annotations.begin(),
                existing.annotations.end()
            );
            std::ranges::sort(merged.annotations);

            if (hidesEndpoint(merged, diagnostic))
            {
                previous += 1;
                continue;
            }

            excerpt = std::move(merged);
            excerpts.erase(excerpts.begin() + static_cast<std::ptrdiff_t>(previous));
            previous = 0;
        }

        excerpts.push_back(std::move(excerpt));
    }

    for (size_t index = 0; index < diagnostic.annotations.size(); index++)
    {
        auto const& annotation = diagnostic.annotations[index];
        auto const& location   = annotation.location;
        auto const  excerpt =
            std::ranges::find_if(excerpts, [&](Excerpt const& candidate) {
                return candidate.annotations.front() == index;
            });

        if (excerpt != excerpts.end())
        {
            printExcerpt(*excerpt, diagnostic);
            continue;
        }

        bool const   source = source_tree_ != nullptr && location.line() > 0;
        size_t const count =
            source ? source_tree_->getFile(location.fileIndex()).lineCount() : 0;

        if (source && count != 0 && location.line() <= count + 1) continue;

        printLocation(location);

        auto const label =
            index == 0 ? annotation.label.value_or("") : annotation.message;

        if (!label.empty()) out_ << "  " << label << '\n';

        if (location.isCore() && index == 0
            && (diagnostic.level == DiagnosticLevel::ERROR
                || diagnostic.level == DiagnosticLevel::WARNING))
        {
            out_ << "ance: " << color(ansi::ColorCritical) << "internal error"
                 << color(ansi::ColorReset) << ": " << color(ansi::ColorCritical)
                 << "Warnings and errors in core code indicate a critical language "
                    "or compiler issue!"
                 << color(ansi::ColorReset) << "\n\n";
        }
    }
}

ance::core::PrintingDiagnosticSink::PrintingDiagnosticSink(
    sources::SourceTree& source_tree,
    std::ostream&        out,
    bool const           color_enabled
)
    : implementation_(
          utility::makeOwned<Implementation>(&source_tree, out, color_enabled)
      )
{}

ance::core::PrintingDiagnosticSink::PrintingDiagnosticSink(
    std::ostream& out,
    bool const    color_enabled
)
    : implementation_(utility::makeOwned<Implementation>(nullptr, out, color_enabled))
{}

ance::core::PrintingDiagnosticSink::~PrintingDiagnosticSink() = default;

void ance::core::PrintingDiagnosticSink::receiveDiagnostic(Diagnostic const& diagnostic)
{
    implementation_->receiveDiagnostic(diagnostic);
}

void ance::core::PrintingDiagnosticSink::receiveSummary(DiagnosticSummary const& summary)
{
    implementation_->receiveSummary(summary);
}
