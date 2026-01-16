#include "../include/Superblock.h"
#include "../helperStructs/IntParser.h"

#include <cstdint>
#include <vector>

// =====================================================
// Serialization
// =====================================================

/**
 * @brief Serializes the superblock into raw bytes.
 *
 * The superblock is stored at a fixed position (offset 0)
 * and contains global filesystem metadata.
 *
 * Layout (in order):
 *  - magic (uint32_t)
 *  - blockSize
 *  - totalBlocks
 *  - totalInodes
 *  - filesystem size
 *  - freeBlocks
 *  - freeInodes
 *  - inodeBitmapOffset
 *  - blockBitmapOffset
 *  - inodeTableOffset
 *  - dataBlocksOffset
 *  - rootNodeId
 *
 * All multi-byte values are written explicitly to avoid
 * compiler padding or platform-dependent layout.
 *
 * @return Serialized superblock bytes
 */
std::vector<char> Superblock::toBytes() const {
    std::vector<char> out;
    out.reserve(BYTE_SIZE);

    auto append32 = [&](uint32_t value) {
        auto bytes = IntParser::writeU32(value);
        out.insert(out.end(), bytes.begin(), bytes.end());
    };

    auto append64 = [&](uint64_t value) {
        auto bytes = IntParser::writeU64(value);
        out.insert(out.end(), bytes.begin(), bytes.end());
    };

    append32(magic);

    append64(blockSize);
    append64(totalBlocks);
    append64(totalInodes);
    append64(size);

    append64(freeBlocks);
    append64(freeInodes);

    append64(inodeBitmapOffset);
    append64(blockBitmapOffset);
    append64(inodeTableOffset);
    append64(dataBlocksOffset);
    append64(rootNodeId);

    return out;
}

/**
 * @brief Deserializes a superblock from raw bytes.
 *
 * Reconstructs the superblock exactly as written by toBytes().
 *
 * @param data Raw bytes read from disk
 * @return Parsed Superblock instance
 */
Superblock Superblock::fromBytes(std::vector<char> data) {
    Superblock sb;
    size_t offset = 0;

    auto read32 = [&](uint32_t& value) {
        value = IntParser::readU32(
            std::vector<char>(
                data.begin() + offset,
                data.begin() + offset + 4
            )
        );
        offset += 4;
    };

    auto read64 = [&](uint64_t& value) {
        value = IntParser::readU64(
            std::vector<char>(
                data.begin() + offset,
                data.begin() + offset + 8
            )
        );
        offset += 8;
    };

    read32(sb.magic);

    read64(sb.blockSize);
    read64(sb.totalBlocks);
    read64(sb.totalInodes);
    read64(sb.size);

    read64(sb.freeBlocks);
    read64(sb.freeInodes);

    read64(sb.inodeBitmapOffset);
    read64(sb.blockBitmapOffset);
    read64(sb.inodeTableOffset);
    read64(sb.dataBlocksOffset);
    read64(sb.rootNodeId);

    return sb;
}
