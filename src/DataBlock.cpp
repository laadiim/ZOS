#include "../include/DataBlock.h"
#include <cstring>
#include <vector>

#include "INode.h"

// =====================================================
// Constructors
// =====================================================

/**
 * @brief Constructs an empty data block.
 *
 * The block payload is initialized to zero.
 */
DataBlock::DataBlock() {
    clear();
}

// =====================================================
// Raw access
// =====================================================

/**
 * @brief Returns a mutable pointer to the raw block data.
 *
 * Intended for low-level I/O (serialization, disk writes).
 */
uint8_t* DataBlock::data() {
    return buffer.data();
}

/**
 * @brief Returns a read-only pointer to the raw block data.
 */
const uint8_t* DataBlock::data() const {
    return buffer.data();
}

// =====================================================
// Helper methods
// =====================================================

/**
 * @brief Clears the block contents.
 *
 * All bytes in the block payload are set to zero.
 */
void DataBlock::clear() {
    buffer.fill(INode::NO_BLOCK);
}

/**
 * @brief Writes data into the block at a given offset.
 *
 * @param input  Source data buffer
 * @param length Number of bytes to write
 * @param offset Offset inside the block
 *
 * @return true  if the write succeeded
 * @return false if the write would exceed block bounds
 *
 * This method performs strict bounds checking to prevent
 * memory corruption.
 */
bool DataBlock::write(const std::vector<char>& input,
                      size_t length,
                      size_t offset) {
    // Writing beyond block size is not allowed
    if (offset + length > BLOCK_SIZE) {
        return false;
    }

    // Cannot write more data than provided
    if (length > input.size()) {
        return false;
    }

    std::memcpy(buffer.data() + offset, input.data(), length);
    return true;
}

/**
 * @brief Reads data from the block.
 *
 * @param length Number of bytes to read
 * @param offset Offset inside the block
 *
 * @return Vector containing the requested data
 *
 * If the read exceeds block size, it is safely clamped.
 */
std::vector<char> DataBlock::read(size_t length, size_t offset) const {
    if (offset >= BLOCK_SIZE) {
        return {};
    }

    // Clamp read length to block boundary
    if (offset + length > BLOCK_SIZE) {
        length = BLOCK_SIZE - offset;
    }

    std::vector<char> out(length);
    std::memcpy(out.data(), buffer.data() + offset, length);
    return out;
}

// =====================================================
// Serialization
// =====================================================

/**
 * @brief Serializes the block payload to raw bytes.
 *
 * @return Vector of bytes representing the block contents
 *
 * The block ID is NOT included; it is managed separately
 * by filesystem metadata.
 */
std::vector<char> DataBlock::toBytes() const {
    return std::vector<char>(buffer.begin(), buffer.end());
}

/**
 * @brief Constructs a DataBlock from raw bytes.
 *
 * @param data Serialized block payload
 * @param id   Block identifier
 *
 * @return Initialized DataBlock instance
 *
 * Extra input data is truncated; missing data is zero-filled.
 */
DataBlock DataBlock::fromBytes(const std::vector<char>& data, uint64_t id) {
    DataBlock block;
    block.clear();

    const size_t n = std::min(data.size(),
                              static_cast<size_t>(BLOCK_SIZE));
    if (n > 0) {
        std::memcpy(block.buffer.data(), data.data(), n);
    }

    block.id = id;
    return block;
}
