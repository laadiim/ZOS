#include "../include/FileHandler.h"

#include <algorithm>

// =====================================================
// READ FILE
// =====================================================

/**
 * @brief Reads the entire contents of a file inode.
 *
 * @param filesystem Reference to the filesystem
 * @param node File inode
 *
 * @return File contents as std::string, or std::nullopt on error
 *
 * The method reads only data blocks referenced by the inode and
 * respects the file size stored in inode metadata.
 */
std::optional<std::string>
FileHandler::ReadFile(Filesystem& filesystem, INode& node) {
    if (!node.isFile()) {
        return std::nullopt;
    }

    std::string result;
    result.reserve(node.size);

    // Read ONLY data blocks referenced by the inode
    auto blocks = node.GetDataLinks(filesystem);
    uint64_t remaining = node.size;

    for (uint64_t blockId : blocks) {
        if (remaining == 0) {
            break;
        }

        DataBlock block = filesystem.ReadBlock(blockId);
        auto data = block.toBytes();

        uint64_t toRead = std::min<uint64_t>(remaining, data.size());
        result.append(data.data(), toRead);
        remaining -= toRead;
    }

    // Incomplete read indicates filesystem inconsistency
    if (remaining != 0) {
        return std::nullopt;
    }

    return result;
}

// =====================================================
// WRITE FILE (overwrite)
// =====================================================

/**
 * @brief Overwrites the contents of a file.
 *
 * @param filesystem Reference to the filesystem
 * @param node File inode
 * @param data New file data
 *
 * @return "OK" on success, std::nullopt on failure
 *
 * Existing data blocks are freed before new data is written.
 * The inode metadata is updated accordingly.
 */
std::optional<std::string>
FileHandler::WriteFile(
    Filesystem& filesystem,
    INode& node,
    const std::vector<char>& data) {

    if (!node.isFile()) {
        return std::nullopt;
    }

    // 1️⃣ Free ONLY data blocks owned by this inode
    auto oldBlocks = node.GetDataLinks(filesystem);
    for (uint64_t blockId : oldBlocks) {
        filesystem.FreeBlock(blockId);
    }

    node.clearBlocks();
    node.size = 0;

    // 2️⃣ Write new file contents
    size_t written = 0;
    size_t total = data.size();

    while (written < total) {
        auto blockOpt = filesystem.AllocateBlock();
        if (!blockOpt) {
            return std::nullopt;
        }

        uint64_t blockId = blockOpt->id;

        if (!node.AttachBlock(blockId, filesystem)) {
            filesystem.FreeBlock(blockId);
            return std::nullopt;
        }

        DataBlock block;
        block.clear();
        block.id = blockId;

        size_t toWrite = std::min(
            static_cast<size_t>(DataBlock::BLOCK_SIZE),
            total - written
        );

        block.write(
            std::vector<char>(
                data.begin() + written,
                data.begin() + written + toWrite),
            toWrite,
            0
        );

        filesystem.WriteBlock(block);

        written += toWrite;
        node.size += toWrite;
    }

    return std::string("OK");
}

// =====================================================
// COPY FILE DATA
// =====================================================

/**
 * @brief Copies file data from one inode to another.
 *
 * @param filesystem Reference to the filesystem
 * @param src Source file inode
 * @param dst Destination file inode
 *
 * @return true on success, false on failure
 *
 * Only file data blocks are copied. Destination inode is cleared
 * before the copy starts.
 */
bool FileHandler::CopyData(
    Filesystem& filesystem,
    INode& src,
    INode& dst) {

    if (!src.isFile() || !dst.isFile()) {
        return false;
    }

    // 1️⃣ Clear destination file data
    auto dstDataBlocks = dst.GetDataLinks(filesystem);
    for (uint64_t blockId : dstDataBlocks) {
        filesystem.FreeBlock(blockId);
    }
    dst.clearBlocks();
    dst.size = 0;

    // 2️⃣ Copy ONLY data blocks from source
    auto srcDataBlocks = src.GetDataLinks(filesystem);
    uint64_t remaining = src.size;

    for (uint64_t srcBlockId : srcDataBlocks) {
        if (remaining == 0) break;

        DataBlock srcBlock = filesystem.ReadBlock(srcBlockId);
        auto data = srcBlock.toBytes();

        uint64_t toCopy = std::min<uint64_t>(remaining, data.size());

        auto newBlockOpt = filesystem.AllocateBlock();
        if (!newBlockOpt) return false;

        uint64_t dstBlockId = newBlockOpt->id;

        if (!dst.AttachBlock(dstBlockId, filesystem)) {
            filesystem.FreeBlock(dstBlockId);
            return false;
        }

        DataBlock dstBlock;
        dstBlock.clear();
        dstBlock.id = dstBlockId;

        dstBlock.write(
            std::vector<char>(data.begin(), data.begin() + toCopy),
            toCopy,
            0
        );

        filesystem.WriteBlock(dstBlock);

        remaining -= toCopy;
        dst.size += toCopy;
    }

    return remaining == 0;
}
