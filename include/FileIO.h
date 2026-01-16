#pragma once

#include <cstdint>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

/**
 * @class FileIO
 * @brief Low-level random-access file I/O wrapper.
 *
 * FileIO provides basic byte-level read and write operations
 * on a file using explicit offsets. It is intended to be used
 * as the backend for accessing a filesystem image stored
 * in a regular host file.
 *
 * This class is deliberately minimal and does NOT:
 *  - interpret filesystem structures
 *  - manage block allocation
 *  - perform buffering or caching
 *
 * All filesystem logic is implemented in higher layers.
 */
class FileIO {
public:
    /**
     * @brief Default constructor.
     *
     * Creates an uninitialized FileIO instance.
     * No file is opened until OpenFile() or Create() is called.
     */
    FileIO() = default;

    /**
     * @brief Opens an existing file for binary read/write access.
     *
     * Typically used to open a filesystem image.
     * The file must already exist.
     *
     * @param file Path to the file to open.
     * @return 0 on success, non-zero on failure.
     *
     * The file is opened in binary mode to avoid platform-specific
     * transformations (e.g., newline conversions on Windows).
     */
    int OpenFile(const std::string& file);

    /**
     * @brief Writes raw data to the file at a given byte offset.
     *
     * @param offset Byte offset from the beginning of the file.
     * @param data Data buffer to write.
     *
     * @return True on success, false on failure.
     *
     * This function performs no alignment or bounds checks.
     * The caller must ensure the offset and data size are valid.
     */
    bool Write(std::streamoff offset,
               const std::vector<char>& data);

    /**
     * @brief Reads raw data from the file at a given byte offset.
     *
     * @param offset Byte offset from the beginning of the file.
     * @param size Maximum number of bytes to read.
     *
     * @return Vector containing the bytes read.
     *
     * The returned vector may contain fewer than @p size bytes
     * if the end of file is reached or an error occurs.
     */
    std::vector<char> Read(std::streamoff offset,
                           std::streamsize size);

    /**
     * @brief Flushes buffered output to disk.
     *
     * @return True if flushing succeeded, false otherwise.
     *
     * Ensures all pending write operations are physically
     * written to the underlying file.
     */
    bool Flush();

    /**
     * @brief Clears the entire file by overwriting it with zeros.
     *
     * The file size remains unchanged.
     * Useful during filesystem formatting.
     */
    void Empty();

    /**
     * @brief Resizes the underlying file.
     *
     * @param size New size in bytes.
     * @return True on success, false on failure.
     *
     * The file is closed and reopened internally.
     */
    bool Resize(uint64_t size);

    /**
     * @brief Checks whether a file is currently open.
     *
     * @return True if a file stream is open.
     */
    bool Open();

    /**
     * @brief Creates and opens a new file.
     *
     * Any existing file with the same name is truncated.
     *
     * @param filename Path to the file to create.
     * @param size Initial file size in bytes.
     *
     * @return True on success, false on failure.
     */
    bool Create(const std::string& filename,
                uint64_t size);

    /**
     * @brief Closes the currently open file.
     *
     * Safe to call even if no file is open.
     */
    void Close();

    /**
     * @brief Destructor.
     *
     * Closes the file stream if it is open.
     */
    ~FileIO() = default;

private:
    /** File stream used for low-level I/O operations. */
    std::unique_ptr<std::fstream> stream;

    /** Path of the currently opened file. */
    std::string file;
};
