#ifndef ANCE_SOURCES_SOURCEFILE_H
#define ANCE_SOURCES_SOURCEFILE_H

#include <filesystem>
#include <vector>

namespace ance::sources
{
    /// Represents a source code file and stores the content in memory.
    /// The files are stored in UTF-32 encoding.
    class SourceFile
    {
      public:
        /// Create a source file from a file in the file system.
        /// \param base_directory The base directory.
        /// \param file The path to the file from the base directory.
        /// \param index The index of the file in the source tree.
        SourceFile(
            std::filesystem::path const& base_directory,
            std::filesystem::path const& file,
            size_t                       index
        );

        SourceFile(SourceFile const& other) = delete;
        SourceFile(SourceFile&& other)      = delete;

        /// Whether the file was successfully read.
        /// \return True if the file was read successfully, false otherwise.
        [[nodiscard]] bool isOk() const;

        /// Get a string view of a source line.
        /// \param line The line number, starting from 1.
        /// \return A view of the line.
        [[nodiscard]] std::u32string_view getLine(size_t line) const;

        /// Get the number of source lines.
        /// \return The number of lines read from the source file.
        [[nodiscard]] size_t lineCount() const;

        /// Get a string view of a slice of a line.
        /// \param line The line number.
        /// \param column_start The first column to include, starting with index 1.
        /// \param column_end The last column to include.
        /// \return A view of the slice.
        [[nodiscard]] std::u32string_view getLineSlice(
            size_t       line,
            unsigned int column_start,
            unsigned int column_end
        ) const;

        /// Get the path to the source file.
        /// \return The path, relative to the base directory.
        [[nodiscard]] std::filesystem::path const& getRelativePath() const;

        /// Get the absolute path to the source file.
        /// \return The absolute path.
        [[nodiscard]] std::filesystem::path const& getAbsolutePath() const;

        /// Get the path from the base directory to the directory containing the source file.
        /// \return The path to the directory.
        [[nodiscard]] std::filesystem::path getDirectory() const;

        /// Get the file name.
        /// \return The file name.
        [[nodiscard]] std::filesystem::path getFilename() const;

        /// Get the index of the file in the source tree.
        /// \return The index.
        [[nodiscard]] size_t index() const;

      private:
        std::vector<std::u32string> lines_;

        std::filesystem::path relative_path_;
        std::filesystem::path absolute_path_;

        size_t index_;
        bool   is_ok_;
    };
}

#endif
