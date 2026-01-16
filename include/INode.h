#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

class Filesystem;

/**
 * @enum INodeType
 * @brief Type of inode.
 *
 * Determines how the inode should be interpreted by the filesystem.
 * The value is stored on disk as an integer.
 */
enum INodeType : uint64_t {
    File      = 1,  /**< Regular file */
    Directory = 2   /**< Directory */
};

/**
 * @class INode
 * @brief Represents an inode in the filesystem.
 *
 * An inode stores metadata about a file or directory and references
 * to data blocks containing its contents.
 *
 * IMPORTANT:
 *  - Inodes do NOT store filenames
 *  - Filenames are stored in directory entries
 *  - Directories are files whose contents are directory entries
 *
 * The inode structure is serialized explicitly to ensure a stable
 * on-disk format independent of compiler padding.
 */
class INode {
public:
    // =====================================================
    // Persistent metadata (stored on disk)
    // =====================================================

    /** Unique inode identifier (index in inode table). */
    uint64_t id;

    /**
     * @brief Inode type.
     *
     * Stored as an integer but represents values from INodeType.
     */
    uint64_t type;

    /** Size of the file or directory in bytes. */
    uint64_t size;

    /** Number of directory entries referencing this inode. */
    uint64_t linkCount;

    // =====================================================
    // Block references
    // =====================================================

    /** Number of direct data block references. */
    static constexpr uint64_t DIRECT_BLOCKS = 5;

    /** Special value indicating that a block reference is unused. */
    static constexpr uint64_t NO_BLOCK = 0xFFFFFFFFFFFFFFFF;

    /**
     * @brief Direct data block references.
     *
     * Each entry stores the ID of a data block.
     * These blocks store file data or directory entries.
     */
    std::array<uint64_t, DIRECT_BLOCKS> directBlocks;

    /**
     * @brief Single indirect block reference.
     *
     * Points to a block that contains an array of block IDs.
     * Used when direct blocks are exhausted.
     */
    uint64_t indirectBlock;

    /**
     * @brief Double indirect block reference.
     *
     * Points to a block containing references to other indirect blocks.
     * Allows files to grow beyond single indirect limits.
     */
    uint64_t indirectBlock2;

    // =====================================================
    // Constructors
    // =====================================================

    /**
     * @brief Default constructor.
     *
     * Creates an empty inode with no allocated blocks.
     * Typically used when:
     *  - loading inode data from disk
     *  - creating a temporary placeholder inode
     */
    INode();

    /**
     * @brief Constructor for a newly created inode.
     *
     * Initializes a new inode of the given type.
     *
     * @param nodeId Unique inode identifier.
     * @param type Type of inode (file or directory).
     */
    INode(uint64_t nodeId, INodeType type);

    // =====================================================
    // Block access helpers
    // =====================================================

    /**
     * @brief Returns all data block references of this inode.
     *
     * Includes:
     *  - all direct blocks
     *  - all blocks referenced through indirect blocks
     *
     * Only actual data blocks are returned (indirect metadata blocks
     * are excluded).
     *
     * @param filesystem Filesystem used to resolve indirect blocks.
     * @return Vector of data block IDs.
     */
    std::vector<uint64_t> GetDataLinks(Filesystem& filesystem);

    /**
     * @brief Returns all blocks associated with this inode.
     *
     * Includes:
     *  - data blocks
     *  - indirect blocks
     *  - double indirect blocks
     *
     * Used primarily for deallocation.
     *
     * @param filesystem Filesystem used to resolve indirect blocks.
     * @return Vector of all related block IDs.
     */
    std::vector<uint64_t> GetBlocks(Filesystem& filesystem);

    /**
     * @brief Attaches a data block to the inode.
     *
     * The block is added as:
     *  - a direct block if available
     *  - otherwise through indirect blocks
     *
     * Allocates indirect blocks automatically if required.
     *
     * @param blockId ID of the data block to attach.
     * @param filesystem Filesystem used for block allocation.
     * @return True on success, false if no space is available.
     */
    bool AttachBlock(uint64_t blockId, Filesystem& filesystem);

    // =====================================================
    // Type helpers
    // =====================================================

    /** @return True if inode represents a regular file. */
    bool isFile() const;

    /** @return True if inode represents a directory. */
    bool isDirectory() const;

    /**
     * @brief Clears all block references.
     *
     * Does NOT free blocks in the bitmap.
     * Only resets inode metadata.
     *
     * Block deallocation must be handled by Filesystem.
     */
    void clearBlocks();

    // =====================================================
    // Serialization
    // =====================================================

    /** Size of serialized inode in bytes. */
    static constexpr size_t BYTE_SIZE = 88;

    /**
     * @brief Serializes the inode into a fixed-size byte array.
     *
     * On-disk layout (all uint64_t):
     *
     *   offset | field
     *   -------+-------------------------
     *     0    | id
     *     8    | type
     *    16    | size
     *    24    | linkCount
     *    32    | directBlocks[0]
     *    40    | directBlocks[1]
     *    48    | directBlocks[2]
     *    56    | directBlocks[3]
     *    64    | directBlocks[4]
     *    72    | indirectBlock
     *    80    | indirectBlock2
     *
     * Total size: 88 bytes
     *
     * @return Serialized inode data.
     */
    std::vector<char> toBytes() const;

    /**
     * @brief Deserializes an inode from raw bytes.
     *
     * Reconstructs an inode exactly as written by toBytes().
     *
     * @param data Raw inode data read from disk.
     * @return Reconstructed inode.
     */
    static INode fromBytes(std::vector<char> data);
};
