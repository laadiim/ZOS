#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../helperStructs/CommandResultMessage.h"
#include "Bitmap.h"
#include "DataBlock.h"
#include "FileIO.h"
#include "INode.h"
#include "Superblock.h"

class INode;
enum INodeType : uint64_t;

/**
 * @brief Maximum filename length stored in directory entries.
 *
 * Filenames are stored as fixed-size fields on disk.
 * Shorter names are padded with zero bytes.
 */
const int FILENAME_SIZE = 12;

/**
 * @class Filesystem
 * @brief Inode-based filesystem implementation.
 *
 * This class represents the core logic of a custom inode-based filesystem.
 * It is responsible for:
 *
 *  - inode and data block management
 *  - directory structure maintenance
 *  - absolute and relative path resolution
 *  - allocation and deallocation of filesystem resources
 *
 * IMPORTANT DESIGN NOTES:
 *  - This class performs NO user interaction.
 *  - All user input/output is handled by a shell or CLI layer.
 *  - Errors are reported using CommandResultMessage instead of exceptions.
 *
 * The entire filesystem state is stored persistently
 * inside a single filesystem image file.
 */
class Filesystem {
public:
    /**
     * @brief Constructs a filesystem instance bound to an image file.
     *
     * If the image file exists and contains a valid superblock,
     * the filesystem is loaded. Otherwise, the filesystem remains
     * unformatted until format() is called.
     *
     * @param imagePath Path to the filesystem image file.
     */
    explicit Filesystem(const std::string& imagePath);

    /**
     * @brief Checks whether the filesystem is formatted.
     *
     * @return True if the filesystem image contains valid metadata,
     *         false otherwise.
     */
    bool IsFormated() const;

    /**
     * @brief Resolves a filesystem path to an inode ID.
     *
     * Supports:
     *  - absolute paths
     *  - relative paths
     *  - "." and ".."
     *
     * @param path Filesystem path.
     * @return Inode ID if the path exists, std::nullopt otherwise.
     */
    std::optional<uint64_t> ResolvePath(const std::string& path);

    // =====================================================
    // File and directory creation / removal
    // =====================================================

    /**
     * @brief Creates a file or directory.
     *
     * Behavior:
     *  - Allocates a new inode of the given type
     *  - Adds a directory entry in the parent directory
     *  - Does NOT allocate data blocks for files
     *
     * Parent directories must already exist.
     *
     * @param path Absolute or relative filesystem path.
     * @param type Inode type (File or Directory).
     * @return Result of the operation.
     */
    CommandResultMessage createFile(const std::string& path,
                                    INodeType type);

    /**
     * @brief Removes a file or directory.
     *
     * Behavior:
     *  - Removes directory entry
     *  - Decrements inode link count
     *  - Frees inode and data blocks if link count reaches zero
     *
     * Directories must be empty (except "." and "..").
     *
     * @param path Path to the file or directory.
     * @return Result of the operation.
     */
    CommandResultMessage removeFile(const std::string& path);

    // =====================================================
    // File operations
    // =====================================================

    /**
     * @brief Reads the contents of a file.
     *
     * Equivalent to the UNIX `cat` command.
     *
     * @param path Path to the file.
     * @return File contents or error.
     */
    CommandResultMessage readFile(const std::string& path);

    /**
     * @brief Writes data to a file (overwrite).
     *
     * Existing file contents are discarded.
     * New data blocks are allocated as needed.
     *
     * @param path Path to the file.
     * @param data Data to be written.
     * @return Result of the operation.
     */
    CommandResultMessage writeFile(const std::string& path,
                                   const std::string& data);

    /**
     * @brief Copies a file.
     *
     * Creates a new inode and copies all file data.
     * The source file remains unchanged.
     *
     * @param src Source file path.
     * @param dst Destination file path.
     * @return Result of the operation.
     */
    CommandResultMessage copyFile(const std::string& src,
                                  const std::string& dst);

    /**
     * @brief Moves or renames a file or directory.
     *
     * Implemented by updating directory entries.
     *
     * @param src Source path.
     * @param dst Destination path.
     * @return Result of the operation.
     */
    CommandResultMessage moveFile(const std::string& src,
                                  const std::string& dst);

    // =====================================================
    // Directory navigation
    // =====================================================

    /**
     * @brief Lists contents of a directory.
     *
     * Equivalent to the UNIX `ls` command.
     *
     * @param path Path to the directory.
     * @return Directory listing or error.
     */
    CommandResultMessage listDirectory(const std::string& path);

    /**
     * @brief Changes the current working directory.
     *
     * Affects resolution of relative paths.
     *
     * @param path Target directory path.
     * @return Result of the operation.
     */
    CommandResultMessage changeDirectory(const std::string& path);

    /**
     * @brief Returns the current working directory.
     *
     * Equivalent to the UNIX `pwd` command.
     *
     * @return Current directory path.
     */
    CommandResultMessage printWorkingDirectory();

    // =====================================================
    // Metadata & statistics
    // =====================================================

    /**
     * @brief Retrieves metadata for a file or directory.
     *
     * @param path Path to a filesystem object.
     * @return Metadata information.
     */
    CommandResultMessage getInfo(const std::string& path);

    /**
     * @brief Retrieves global filesystem statistics.
     *
     * @return Filesystem statistics.
     */
    CommandResultMessage statFS() const;

    // =====================================================
    // Filesystem control
    // =====================================================

    /**
     * @brief Formats the filesystem image.
     *
     * Reinitializes:
     *  - superblock
     *  - inode bitmap
     *  - block bitmap
     *  - root directory
     *
     * WARNING: All existing data is lost.
     *
     * @param size Filesystem size (e.g. "100MB").
     * @return Result of the operation.
     */
    CommandResultMessage format(const std::string& size);

    // =====================================================
    // Low-level helpers (internal use)
    // =====================================================

    INode ReadINode(uint64_t inodeId);
    void WriteINode(INode inode);

    DataBlock ReadBlock(uint64_t blockId);
    void WriteBlock(DataBlock block);

    std::optional<INode> AllocateINode(INodeType type,
                                       uint64_t parentNodeId);
    void FreeNode(uint64_t nodeId);

    std::optional<DataBlock> AllocateBlock();
    void FreeBlock(uint64_t blockId);

    /**
     * @brief Creates a hard link to a file.
     *
     * Adds a new directory entry pointing to an existing inode
     * and increments the inode link count.
     *
     * @param file Existing file path.
     * @param newPath New link path.
     * @return Result of the operation.
     */
    CommandResultMessage link(const std::string& file,
                              const std::string& newPath);

    /**
     * @brief Flushes all filesystem metadata to disk.
     *
     * Writes the superblock and allocation bitmaps.
     */
    void Flush();

private:
    /** Path to the filesystem image file. */
    std::string imagePath;

    /** Low-level file I/O handler. */
    std::unique_ptr<FileIO> FileIOHandler;

    /** Indicates whether the filesystem is formatted. */
    bool formated;

    /** Expected magic number in the superblock. */
    const long magicNumber = 0xDEADBEEF;

    /** Superblock containing global filesystem metadata. */
    Superblock superblock;

    /** Bitmap tracking inode allocation. */
    Bitmap nodeBmp;

    /** Bitmap tracking data block allocation. */
    Bitmap blockBmp;

    /** Current working directory inode. */
    INode currentNode;
};
