#pragma once

#include <cstdint>
#include <vector>

// =====================================================
// Constants
// =====================================================

/**
 * @brief Mask for one byte (8 bits).
 */
constexpr int FullByte = 0xFF;

/**
 * @brief Number of bits in a byte.
 */
constexpr int ByteSize = 8;

// =====================================================
// Integer serialization helper
// =====================================================

/**
 * @brief Helper class for serializing integers to raw bytes.
 *
 * This class provides explicit, endian-stable conversion between
 * integer values and byte arrays.
 *
 * IMPORTANT:
 *  - Little-endian format is used intentionally
 *  - This guarantees consistency across platforms
 *  - No reliance on compiler layout or casting
 */
class IntParser {
public:
    /**
     * @brief Serializes a 32-bit unsigned integer.
     *
     * @param value Integer value
     * @return Vector of 4 bytes (little-endian)
     */
    static std::vector<char> writeU32(uint32_t value) {
        std::vector<char> out(4);
        for (int i = 0; i < 4; ++i) {
            out[i] = static_cast<char>(
                (value >> (i * ByteSize)) & FullByte
            );
        }
        return out;
    }

    /**
     * @brief Serializes a 64-bit unsigned integer.
     *
     * @param value Integer value
     * @return Vector of 8 bytes (little-endian)
     */
    static std::vector<char> writeU64(uint64_t value) {
        std::vector<char> out(8);
        for (int i = 0; i < 8; ++i) {
            out[i] = static_cast<char>(
                (value >> (i * ByteSize)) & FullByte
            );
        }
        return out;
    }

    /**
     * @brief Deserializes a 32-bit unsigned integer.
     *
     * @param src Vector containing at least 4 bytes
     * @return Parsed integer value
     */
    static uint32_t readU32(const std::vector<char>& src) {
        return  static_cast<uint32_t>(static_cast<uint8_t>(src[0]))
              | (static_cast<uint32_t>(static_cast<uint8_t>(src[1])) << 8)
              | (static_cast<uint32_t>(static_cast<uint8_t>(src[2])) << 16)
              | (static_cast<uint32_t>(static_cast<uint8_t>(src[3])) << 24);
    }

    /**
     * @brief Deserializes a 64-bit unsigned integer.
     *
     * @param src Vector containing at least 8 bytes
     * @return Parsed integer value
     */
    static uint64_t readU64(const std::vector<char>& src) {
        uint64_t value = 0;
        for (int i = 0; i < 8; ++i) {
            value |= static_cast<uint64_t>(
                static_cast<uint8_t>(src[i])
            ) << (i * ByteSize);
        }
        return value;
    }
};
