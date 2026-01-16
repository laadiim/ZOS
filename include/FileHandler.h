#pragma once

#include "Filesystem.h"
#include "INode.h"

#include <optional>
#include <string>
#include <vector>

/**
 * @class FileHandler
 * @brief Helper class for file data manipulation.
 *
 * FileHandler provides static helper functions that operate
 * on file inodes. It encapsulates all logic related to:
 *
 *  - reading file contents from data blocks
 *  - writing file contents to data blocks
 *  - copying file data between inodes
 *
 * This class works exclusively with file inodes
 * (i.e., inodes of type INodeType::File).
 *
 * It does NOT:
 *  - allocate or free inodes
 *  - manage directory entries
 *  - perform path resolution
 *
 * All allocation and persistence is delegated
 * to the Filesystem class.
 */
class FileHandler {
public:
    /**
     * @brief Reads the contents of a file.
     *
     * Reconstructs the file contents by reading all data blocks
     * referenced by the given inode and concatenating their data
     * up to the file size stored in the inode.
     *
     * @param filesystem Reference to the filesystem instance.
     * @param node File inode to read from.
     *
     * @return File contents as a string if successful,
     *         std::nullopt on failure.
     *
     * The operation fails if:
     *  - the inode does not represent a file
     *  - a data block cannot be read correctly
     */
    static std::optional<std::string>
    ReadFile(Filesystem& filesystem,
             INode& node);

    /**
     * @brief Writes data to a file (overwrite).
     *
     * Frees all data blocks currently associated with the inode
     * and writes new data starting from the beginning of the file.
     * New data blocks are allocated as needed.
     *
     * @param filesystem Reference to the filesystem instance.
     * @param node File inode to write to.
     * @param data Data to be written into the file.
     *
     * @return "OK" string on success, std::nullopt on failure.
     *
     * The operation fails if:
     *  - the inode does not represent a file
     *  - data block allocation fails
     */
    static std::optional<std::string>
    WriteFile(Filesystem& filesystem,
              INode& node,
              const std::vector<char>& data);

    /**
     * @brief Copies file data from one inode to another.
     *
     * Reads all data blocks from the source inode and writes
     * their contents into newly allocated data blocks
     * attached to the destination inode.
     *
     * The destination inode is cleared before copying.
     *
     * @param filesystem Reference to the filesystem instance.
     * @param src Source file inode.
     * @param dst Destination file inode.
     *
     * @return True if the copy succeeds, false otherwise.
     *
     * Both inodes must represent files.
     * The source inode remains unchanged.
     */
    static bool
    CopyData(Filesystem& filesystem,
             INode& src,
             INode& dst);
};
