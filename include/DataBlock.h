#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * @class DataBlock
 * @brief Represents a fixed-size data block in the filesystem.
 *
 * A DataBlock is the smallest addressable unit of storage
 * in the filesystem. It contains a fixed-size byte buffer
 * and provides helper methods for reading, writing, clearing,
 * and serializing block contents.
 *
 * Data blocks are referenced by inode structures and stored
 * persistently inside the filesystem image.
 */
class DataBlock {
public:
    /**
     * @brief Size of a single data block in bytes.
     *
     * This value must match the filesystem layout defined
     * in the superblock.
     */
    static constexpr size_t BLOCK_SIZE = 2048;

    /**
     * @brief Default constructor.
     *
     * Creates a new data block with its contents initialized to zero.
     * Newly allocated blocks must not contain leftover data.
     */
    DataBlock();

    // =====================================================
    // Raw access
    // =====================================================

    /**
     * @brief Returns mutable access to the raw block buffer.
     *
     * Intended for low-level filesystem operations
     * such as serialization or direct manipulation.
     *
     * @return Pointer to internal byte buffer.
     */
    uint8_t* data();

    /**
     * @brief Returns read-only access to the raw block buffer.
     *
     * @return Const pointer to internal byte buffer.
     */
    const uint8_t* data() const;

    /**
     * @brief Identifier of the data block.
     *
     * This value corresponds to the block index
     * in the filesystem image.
     */
    uint64_t id;

    // =====================================================
    // Helper methods
    // =====================================================

    /**
     * @brief Clears the block contents.
     *
     * Sets all bytes in the block to zero.
     * This affects only in-memory data; it does not
     * modify allocation metadata.
     */
    void clear();

    /**
     * @brief Writes data into the block at a given offset.
     *
     * @param input Source data buffer.
     * @param length Number of bytes to write.
     * @param offset Offset inside the block.
     *
     * @return True if the write succeeded, false otherwise.
     *
     * The write fails if:
     *  - offset + length exceeds BLOCK_SIZE
     *  - length is greater than input size
     */
    bool write(const std::vector<char>& input,
               size_t length,
               size_t offset = 0);

    /**
     * @brief Reads data from the block.
     *
     * @param length Number of bytes to read.
     * @param offset Offset inside the block.
     *
     * @return Vector containing read data.
     *
     * If the read exceeds block boundaries, the returned
     * data is truncated to the available range.
     * If offset is invalid, an empty vector is returned.
     */
    std::vector<char> read(size_t length,
                           size_t offset = 0) const;

    // =====================================================
    // Serialization
    // =====================================================

    /**
     * @brief Serializes the block to raw bytes.
     *
     * @return Vector containing exactly BLOCK_SIZE bytes.
     */
    std::vector<char> toBytes() const;

    /**
     * @brief Constructs a DataBlock from raw bytes.
     *
     * @param data Raw block data read from disk.
     * @param id Block identifier.
     * @return Reconstructed DataBlock instance.
     *
     * If data is smaller than BLOCK_SIZE, remaining bytes
     * are filled with zeros.
     */
    static DataBlock fromBytes(const std::vector<char>& data,
                               uint64_t id);

private:
    /**
     * @brief Internal fixed-size buffer holding block data.
     */
    std::array<uint8_t, BLOCK_SIZE> buffer;
};
