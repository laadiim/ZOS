#include "../include/FileIO.h"

#include <cstdint>
#include <filesystem> // std::filesystem::exists, resize_file, file_size
#include <fstream>    // std::fstream, std::ofstream
#include <ios>        // std::ios flags
#include <memory>     // std::unique_ptr
#include <string>
#include <vector>

// =====================================================
// File open / create
// =====================================================

/**
 * @brief Opens an existing file for binary read/write access.
 *
 * Typically used to open a filesystem image.
 * The file must already exist.
 *
 * @param file Path to the file
 * @return 0 on success, non-zero on failure
 */
int FileIO::OpenFile(const std::string& file) {
    // Ensure the file exists before opening
    if (!std::filesystem::exists(file)) {
        return 1;
    }

    auto newStream = std::make_unique<std::fstream>(
        file,
        std::ios::in | std::ios::out | std::ios::binary
    );

    if (!newStream->is_open()) {
        return 1;
    }

    stream = std::move(newStream);
    this->file = file;
    return 0;
}

/**
 * @brief Creates a new file and resizes it to a given size.
 *
 * Existing file is truncated.
 *
 * @param filename File path
 * @param size Target file size in bytes
 * @return true on success, false on failure
 */
bool FileIO::Create(const std::string& filename, uint64_t size) {
    // Close any previously opened file
    Close();

    // Create or truncate the file
    {
        std::ofstream ofs(
            filename,
            std::ios::out | std::ios::binary | std::ios::trunc
        );
        if (!ofs.is_open()) {
            return false;
        }
    }

    file = filename;

    // Resize file to requested size
    try {
        std::filesystem::resize_file(
            file,
            static_cast<std::uintmax_t>(size)
        );
    } catch (...) {
        return false;
    }

    // Open file after resizing
    stream = std::make_unique<std::fstream>(
        file,
        std::ios::in | std::ios::out | std::ios::binary
    );

    return stream && stream->is_open();
}

/**
 * @brief Closes the currently opened file.
 */
void FileIO::Close() {
    if (stream && stream->is_open()) {
        stream->close();
    }
    stream.reset();
}

/**
 * @brief Checks whether a file is currently open.
 */
bool FileIO::Open() {
    return stream && stream->is_open();
}

// =====================================================
// Raw I/O
// =====================================================

/**
 * @brief Writes raw bytes to the file at a given offset.
 *
 * @param offset Byte offset from beginning of file
 * @param data Bytes to write
 * @return true on success, false on failure
 */
bool FileIO::Write(std::streamoff offset, const std::vector<char>& data) {
    if (!stream || !stream->is_open() || data.empty()) {
        return false;
    }

    stream->seekp(offset, std::ios::beg);
    if (!(*stream)) {
        stream->clear();
        return false;
    }

    stream->write(
        data.data(),
        static_cast<std::streamsize>(data.size())
    );

    if (!(*stream)) {
        stream->clear();
        return false;
    }

    stream->flush();
    return true;
}

/**
 * @brief Reads raw bytes from the file at a given offset.
 *
 * @param offset Byte offset from beginning of file
 * @param size Maximum number of bytes to read
 *
 * @return Vector of bytes actually read
 */
std::vector<char> FileIO::Read(
    std::streamoff offset,
    std::streamsize size
) {
    std::vector<char> out;

    if (!stream || !stream->is_open() || size <= 0) {
        return out;
    }

    stream->seekg(offset, std::ios::beg);
    if (!(*stream)) {
        stream->clear();
        return out;
    }

    out.resize(static_cast<size_t>(size));
    stream->read(out.data(), size);

    // Resize to actual number of bytes read
    out.resize(static_cast<size_t>(stream->gcount()));
    return out;
}

/**
 * @brief Flushes buffered output to disk.
 *
 * @return true if flush succeeded
 */
bool FileIO::Flush() {
    if (!stream || !stream->is_open()) {
        return false;
    }

    stream->flush();
    return static_cast<bool>(*stream);
}

// =====================================================
// File manipulation helpers
// =====================================================

/**
 * @brief Overwrites the entire file with zero bytes.
 *
 * Keeps file size unchanged.
 *
 * Used for filesystem formatting.
 */
void FileIO::Empty() {
    if (!stream || !stream->is_open() || file.empty()) {
        return;
    }

    std::uintmax_t fileSize = 0;
    try {
        fileSize = std::filesystem::file_size(file);
    } catch (...) {
        return;
    }

    stream->clear();
    stream->seekp(0, std::ios::beg);

    constexpr std::size_t CHUNK_SIZE = 4096;
    std::vector<char> zeros(CHUNK_SIZE, 0);

    std::uintmax_t remaining = fileSize;
    while (remaining > 0) {
        std::size_t chunk = static_cast<std::size_t>(
            std::min<std::uintmax_t>(CHUNK_SIZE, remaining)
        );

        stream->write(
            zeros.data(),
            static_cast<std::streamsize>(chunk)
        );

        if (!(*stream)) {
            stream->clear();
            return;
        }

        remaining -= chunk;
    }

    stream->flush();
}

/**
 * @brief Resizes the underlying file.
 *
 * The file stream is closed and reopened to ensure
 * cross-platform correctness (especially on Windows).
 *
 * @param size New file size in bytes
 * @return true on success, false on failure
 */
bool FileIO::Resize(uint64_t size) {
    if (file.empty()) {
        return false;
    }

    // Close before resizing (required on some platforms)
    if (stream && stream->is_open()) {
        stream->close();
    }

    try {
        std::filesystem::resize_file(
            file,
            static_cast<std::uintmax_t>(size)
        );
    } catch (...) {
        return false;
    }

    stream = std::make_unique<std::fstream>(
        file,
        std::ios::in | std::ios::out | std::ios::binary
    );

    return stream->is_open();
}
