#pragma once

#include "Filesystem.h"
#include "INode.h"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

/**
 * @class DirectoryHandler
 * @brief Helper class for manipulating directory contents.
 *
 * DirectoryHandler provides static helper functions that operate
 * on directory inodes. It encapsulates all logic related to:
 *
 *  - directory entry layout
 *  - reading directory contents
 *  - adding and removing directory entries
 *  - resolving child inode IDs by name
 *
 * A directory is stored as a regular file whose data blocks
 * contain fixed-size directory entries:
 *
 *   [ filename (FILENAME_SIZE bytes) | inodeId (uint64_t) ]
 *
 * Empty directory slots are represented by a filename field
 * filled entirely with zero bytes.
 *
 * This class does NOT manage inode or block allocation directly.
 * All allocation and persistence is delegated to the Filesystem.
 */
class DirectoryHandler {
public:
    /**
     * @brief Finds a child inode by name in a directory.
     *
     * Iterates through all data blocks of the given directory inode
     * and searches for a directory entry with the specified name.
     *
     * @param filesystem Reference to the filesystem instance.
     * @param inode Directory inode to search in.
     * @param name Name of the child entry to find.
     *
     * @return Inode ID of the child if found, std::nullopt otherwise.
     *
     * If the inode is not a directory, the behavior is undefined
     * and should be validated by the caller.
     */
    static std::optional<uint64_t>
    FindChild(Filesystem& filesystem,
              INode& inode,
              std::string name);

    /**
     * @brief Adds a new directory entry.
     *
     * Writes a new directory entry into the directory inode.
     * If there is no free slot in existing data blocks, a new
     * data block is allocated and attached to the inode.
     *
     * @param filesystem Reference to the filesystem instance.
     * @param inode Directory inode to modify.
     * @param childId Inode ID of the child.
     * @param name Fixed-size filename (FILENAME_SIZE bytes).
     *
     * @return Result of the operation.
     *
     * Possible errors:
     *  - NOT_A_DIRECTORY if inode is not a directory
     *  - CANNOT_ALLOCATE_BLOCK if no data block can be allocated
     */
    static CommandResultMessage
    AddChild(Filesystem& filesystem,
             INode& inode,
             uint64_t childId,
             const std::array<char, FILENAME_SIZE>& name);

    /**
     * @brief Retrieves all children of a directory.
     *
     * Reads all directory entries from the directory inode
     * and returns a mapping from filenames to inode IDs.
     *
     * @param filesystem Reference to the filesystem instance.
     * @param inode Directory inode to inspect.
     *
     * @return Map of child names to inode IDs.
     *
     * Empty directory slots are ignored.
     */
    static std::map<std::string, uint64_t>
    GetChildren(Filesystem& filesystem,
                INode& inode);

    /**
     * @brief Removes a directory entry by name.
     *
     * Locates the directory entry with the given name and
     * clears its slot by zeroing the filename and inode ID.
     *
     * @param filesystem Reference to the filesystem instance.
     * @param inode Directory inode to modify.
     * @param name Name of the entry to remove.
     *
     * @return Result of the operation.
     *
     * Possible errors:
     *  - NOT_A_DIRECTORY if inode is not a directory
     *  - PATH_NOT_FOUND if the entry does not exist
     */
    static CommandResultMessage
    RemoveChild(Filesystem& filesystem,
                INode& inode,
                const std::string& name);
};
