#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

/**
 * @brief Filesystem magic number.
 *
 * Used to detect whether a filesystem image is valid and formatted.
 * Stored in the superblock and checked during filesystem initialization.
 */
constexpr uint32_t FILESYSTEM_MAGIC = 0xDEADBEEF;

/**
 * @class Superblock
 * @brief Global filesystem metadata.
 *
 * The superblock is stored at the very beginning of the filesystem image
 * (byte offset 0). It describes:
 *
 *  - filesystem geometry (block size, counts)
 *  - allocation state (free blocks / inodes)
 *  - on-disk layout (offsets of all major structures)
 *
 * The superblock is required to correctly interpret all other data
 * stored in the filesystem image.
 */
class Superblock {
public:
    // ========================
    // Identification
    // ========================

    /**
     * @brief Filesystem magic number.
     *
     * Used to verify that the image file contains a valid filesystem
     * of the expected type.
     */
    uint32_t magic;

    // ========================
    // Geometry
    // ========================

    /**
     * @brief Size of a single data block in bytes.
     *
     * All block allocations and offsets are calculated using this value.
     */
    uint64_t blockSize;

    /**
     * @brief Total number of data blocks in the filesystem.
     */
    uint64_t totalBlocks;

    /**
     * @brief Total number of inodes in the filesystem.
     */
    uint64_t totalInodes;

    /**
     * @brief Total size of the filesystem image in bytes.
     */
    uint64_t size;

    // ========================
    // Allocation state
    // ========================

    /**
     * @brief Number of currently free data blocks.
     */
    uint64_t freeBlocks;

    /**
     * @brief Number of currently free inodes.
     */
    uint64_t freeInodes;

    // ========================
    // Layout (byte offsets)
    // ========================

    /**
     * @brief Byte offset of the inode bitmap.
     *
     * Each bit corresponds to one inode (free / used).
     */
    uint64_t inodeBitmapOffset;

    /**
     * @brief Byte offset of the data block bitmap.
     *
     * Each bit corresponds to one data block (free / used).
     */
    uint64_t blockBitmapOffset;

    /**
     * @brief Byte offset of the inode table.
     *
     * The inode table stores serialized inode structures.
     */
    uint64_t inodeTableOffset;

    /**
     * @brief Byte offset of the first data block.
     */
    uint64_t dataBlocksOffset;

    /**
     * @brief Inode ID of the root directory.
     *
     * Typically inode 0.
     */
    uint64_t rootNodeId;

    // ========================
    // Serialization
    // ========================

    /**
     * @brief Serialized size of the superblock in bytes.
     *
     * This value must remain constant to allow correct deserialization.
     */
    static constexpr std::size_t BYTE_SIZE = 92;

    /**
     * @brief Serializes the superblock into a byte array.
     *
     * The serialized layout is fixed and independent of compiler padding.
     * This method is used when writing the superblock to disk.
     *
     * @return Byte vector containing the serialized superblock.
     */
    std::vector<char> toBytes() const;

    /**
     * @brief Deserializes a superblock from raw bytes.
     *
     * Reconstructs a Superblock instance from data previously written
     * by toBytes().
     *
     * @param data Raw byte data read from the filesystem image.
     * @return Reconstructed Superblock instance.
     */
    static Superblock fromBytes(std::vector<char> data);
};
