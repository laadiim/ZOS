#pragma once

#include <array>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <istream>
#include <ostream>

/**
 * @class Bitmap
 * @brief Bitmap structure for resource allocation.
 *
 * Bitmap is used to track allocation state of fixed-size resources,
 * such as:
 *  - inodes
 *  - data blocks
 *
 * Each bit represents one resource:
 *  - bit = 0 → free
 *  - bit = 1 → allocated
 *
 * The bitmap is stored in a packed byte representation
 * and can be serialized to / deserialized from disk.
 */
class Bitmap {
public:
    /**
     * @brief Constructs a bitmap with given number of bits.
     *
     * All bits are initialized to 0 (free).
     *
     * @param bitCount Number of tracked resources
     */
    explicit Bitmap(uint32_t bitCount);

    // =====================================================
    // Bit access
    // =====================================================

    /**
     * @brief Returns allocation state of a bit.
     *
     * @param index Bit index
     * @return True if bit is set (allocated), false if free
     *
     * @note No bounds checking is performed here;
     *       caller must ensure valid index.
     */
    bool Get(uint32_t index) const;

    /**
     * @brief Sets or clears a bit.
     *
     * @param index Bit index
     * @param value True = allocated, false = free
     *
     * @note No bounds checking is performed here.
     */
    void Set(uint32_t index, bool value);

    // =====================================================
    // Allocation helpers
    // =====================================================

    /**
     * @brief Finds the first free (unset) bit.
     *
     * Used by the filesystem to allocate:
     *  - new inodes
     *  - new data blocks
     *
     * @return Index of first free bit or std::nullopt if full
     */
    std::optional<uint32_t> FindFirstFree() const;

    /**
     * @brief Counts number of free bits.
     *
     * @return Number of free (unset) bits
     */
    uint32_t FreeCount() const;

    // =====================================================
    // Persistence
    // =====================================================

    /**
     * @brief Loads bitmap from raw byte data.
     *
     * Used when mounting an existing filesystem image.
     *
     * @param data Raw bitmap bytes read from disk
     * @return Reconstructed Bitmap instance
     */
    static Bitmap LoadFromBytes(std::vector<char> data);

    /**
     * @brief Serializes bitmap to raw byte data.
     *
     * Used when flushing filesystem metadata to disk.
     *
     * @return Packed bitmap bytes
     */
    std::vector<char> SaveToBytes() const;

    // =====================================================
    // Internal state
    // =====================================================

    /**
     * @brief Number of bits managed by the bitmap.
     */
    uint32_t size;

    /**
     * @brief Packed bit data.
     *
     * Each bit represents one resource.
     * Bits are packed into bytes (LSB-first).
     */
    std::vector<char> data;
};
