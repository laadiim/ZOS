#include "../include/Bitmap.h"
#include <cstdint>
#include <vector>
#include <optional>

/**
 * @brief Constructs a bitmap with a given number of valid bits.
 *
 * Each bit represents one resource (e.g. inode or data block):
 *   - 0 = free
 *   - 1 = allocated
 *
 * Internally, bits are packed into bytes.
 *
 * Padding bits (bits beyond bitCount in the last byte) are automatically
 * marked as allocated so they are never returned as free.
 *
 * @param bitCount Number of usable bits in the bitmap
 */
Bitmap::Bitmap(uint32_t bitCount) : size(bitCount) {
    // Calculate number of bytes needed to store bitCount bits
    uint32_t bytes = (bitCount + 7) / 8;

    // Initialize all bits to 0 (free)
    data.assign(bytes, 0);

    // Mark padding bits in the last byte as "used"
    // This prevents invalid indices from being returned by FindFirstFree()
    uint32_t validBitsInLast = bitCount % 8;
    if (bytes > 0 && validBitsInLast != 0) {
        // Example:
        // validBitsInLast = 3
        // -> bits 0..2 are valid
        // -> bits 3..7 must be marked as allocated
        uint8_t mask = static_cast<uint8_t>(~((1u << validBitsInLast) - 1u));
        data[bytes - 1] |= static_cast<char>(mask);
    }
}

/**
 * @brief Returns the state of a bit.
 *
 * @param index Bit index
 * @return true  if allocated
 * @return false if free
 *
 * Out-of-range indices are treated as allocated to avoid misuse.
 */
bool Bitmap::Get(uint32_t index) const {
    if (index >= size) {
        // Out-of-range bits are considered "used"
        return true;
    }

    uint32_t byte = index / 8;
    uint32_t bit  = index % 8;

    return (data[byte] & (1u << bit)) != 0;
}

/**
 * @brief Sets the state of a bit.
 *
 * @param index Bit index
 * @param value true  = allocated
 *              false = free
 *
 * Out-of-range writes are silently ignored.
 */
void Bitmap::Set(uint32_t index, bool value) {
    if (index >= size) {
        return;
    }

    uint32_t byte = index / 8;
    uint32_t bit  = index % 8;
    uint8_t mask  = static_cast<uint8_t>(1u << bit);

    if (value) {
        data[byte] |= mask;   // mark allocated
    } else {
        data[byte] &= ~mask;  // mark free
    }
}

/**
 * @brief Finds the first free (0) bit in the bitmap.
 *
 * @return Index of the first free bit, or std::nullopt if none exist
 *
 * This method is typically used when allocating a new inode or data block.
 */
std::optional<uint32_t> Bitmap::FindFirstFree() const {
    for (uint32_t byte = 0; byte < data.size(); ++byte) {
        // Skip fully allocated bytes
        if (data[byte] != static_cast<char>(0xFF)) {
            for (uint32_t bit = 0; bit < 8; ++bit) {
                uint32_t index = byte * 8 + bit;

                // Ensure index is within valid range
                if (index < size && !Get(index)) {
                    return index;
                }
            }
        }
    }
    return std::nullopt;
}

/**
 * @brief Counts how many bits are free.
 *
 * @return Number of free bits
 *
 * This is useful for reporting filesystem capacity.
 */
uint32_t Bitmap::FreeCount() const {
    uint32_t count = 0;
    for (uint32_t i = 0; i < size; ++i) {
        if (!Get(i)) { // 0 = free
            ++count;
        }
    }
    return count;
}

/**
 * @brief Reconstructs a bitmap from raw byte data.
 *
 * @param data Serialized bitmap bytes
 * @return Bitmap instance
 *
 * Used when loading bitmap state from disk.
 */
Bitmap Bitmap::LoadFromBytes(std::vector<char> data) {
    Bitmap out(static_cast<uint32_t>(data.size() * 8));
    out.data = std::move(data);
    return out;
}

/**
 * @brief Serializes the bitmap into raw bytes.
 *
 * @return Vector of bytes representing the bitmap
 *
 * Used when writing bitmap state to disk.
 */
std::vector<char> Bitmap::SaveToBytes() const {
    return data;
}
