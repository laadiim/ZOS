#include "../include/DirectoryHandler.h"
#include "../helperStructs/IntParser.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>

// =====================================================
// Internal helpers
// =====================================================

/**
 * @brief Decodes a fixed-length filename from directory entry.
 *
 * Stops at the first null byte.
 */
static std::string DecodeName12(const std::vector<char>& data, size_t offset) {
    std::string s;
    s.reserve(FILENAME_SIZE);

    for (size_t i = 0; i < FILENAME_SIZE; ++i) {
        char c = data[offset + i];
        if (c == '\0') break;
        s.push_back(c);
    }
    return s;
}

/**
 * @brief Checks whether a directory entry slot is empty.
 *
 * A slot is considered empty only if the entire filename field is zeroed.
 */
static bool IsEmptySlot(const std::vector<char>& data, size_t offset) {
    for (size_t i = 0; i < FILENAME_SIZE; ++i) {
        if (data[offset + i] != '\0') {
            return false;
        }
    }
    return true;
}

// =====================================================
// Directory reading
// =====================================================

/**
 * @brief Returns all children of a directory inode.
 *
 * @param filesystem Reference to filesystem
 * @param inode Directory inode
 *
 * @return Map of filename -> inode ID
 *
 * Reads directory entries sequentially from all data blocks.
 */
std::map<std::string, uint64_t>
DirectoryHandler::GetChildren(Filesystem& filesystem, INode& inode) {
    std::map<std::string, uint64_t> out;

    // entry = filename + inode id
    constexpr size_t ENTRY_SIZE = FILENAME_SIZE + sizeof(uint64_t);

    // Only directory data blocks
    auto blocks = inode.GetDataLinks(filesystem);

    for (uint64_t blockId : blocks) {
        DataBlock block = filesystem.ReadBlock(blockId);
        auto data = block.toBytes();

        // Iterate over fixed-size directory slots
        for (size_t off = 0; off + ENTRY_SIZE <= data.size(); off += ENTRY_SIZE) {
            if (IsEmptySlot(data, off)) {
                continue;
            }

            // Decode and validate name
            std::string name;
            name.reserve(FILENAME_SIZE);

            for (size_t i = 0; i < FILENAME_SIZE; ++i) {
                char c = data[off + i];
                if (c == '\0') break;

                // Reject control characters
                if (static_cast<unsigned char>(c) < 32 ||
                    static_cast<unsigned char>(c) > 126) {
                    name.clear();
                    break;
                }
                name.push_back(c);
            }

            if (name.empty()) {
                continue;
            }

            // Read 64-bit inode ID
            uint64_t childId =
                IntParser::readU64(std::vector<char>(
                    data.begin() + off + FILENAME_SIZE,
                    data.begin() + off + FILENAME_SIZE + sizeof(uint64_t)));

            out[name] = childId;
        }
    }

    return out;
}

/**
 * @brief Finds a child inode by name.
 *
 * @param filesystem Filesystem reference
 * @param inode Directory inode
 * @param name Entry name to search for
 *
 * @return inode ID if found, std::nullopt otherwise
 */
std::optional<uint64_t>
DirectoryHandler::FindChild(Filesystem& filesystem,
                            INode& inode,
                            std::string name) {
    constexpr size_t ENTRY_SIZE = FILENAME_SIZE + sizeof(uint64_t);

    auto blocks = inode.GetDataLinks(filesystem);

    for (uint64_t blockId : blocks) {
        DataBlock block = filesystem.ReadBlock(blockId);
        auto data = block.toBytes();

        for (size_t off = 0; off + ENTRY_SIZE <= data.size(); off += ENTRY_SIZE) {
            if (IsEmptySlot(data, off)) continue;

            std::string entryName = DecodeName12(data, off);
            if (entryName != name) continue;

            uint64_t childId =
                IntParser::readU64(std::vector<char>(
                    data.begin() + off + FILENAME_SIZE,
                    data.begin() + off + FILENAME_SIZE + sizeof(uint64_t)));

            return childId;
        }
    }

    return std::nullopt;
}

// =====================================================
// Directory modification
// =====================================================

/**
 * @brief Adds a child entry into a directory.
 *
 * @param filesystem Filesystem reference
 * @param inode Directory inode
 * @param childId Inode ID of child
 * @param name Fixed-length filename
 *
 * @return CommandResultMessage
 */
CommandResultMessage DirectoryHandler::AddChild(
    Filesystem& filesystem,
    INode& inode,
    uint64_t childId,
    const std::array<char, FILENAME_SIZE>& name) {

    if (!inode.isDirectory()) {
        return CommandResultMessage(RESULT_CODES::NOT_A_DIRECTORY);
    }

    constexpr size_t ENTRY_SIZE = FILENAME_SIZE + sizeof(uint64_t);

    // 1) Try to reuse existing empty slot
    auto blocks = inode.GetDataLinks(filesystem);

    for (uint64_t blockId : blocks) {
        DataBlock block = filesystem.ReadBlock(blockId);
        auto data = block.toBytes();

        for (size_t offset = 0; offset + ENTRY_SIZE <= data.size(); offset += ENTRY_SIZE) {
            if (!IsEmptySlot(data, offset)) continue;

            block.write({name.begin(), name.end()}, FILENAME_SIZE, offset);
            block.write(IntParser::writeU64(childId),
                        sizeof(uint64_t),
                        offset + FILENAME_SIZE);

            filesystem.WriteBlock(block);
            inode.size += ENTRY_SIZE;

            return CommandResultMessage(RESULT_CODES::OK);
        }
    }

    // 2) No space → allocate new data block
    auto newBlock = filesystem.AllocateBlock();
    if (!newBlock) {
        return CommandResultMessage(RESULT_CODES::CANNOT_ALLOCATE_BLOCK);
    }

    if (!inode.AttachBlock(newBlock->id, filesystem)) {
        filesystem.FreeBlock(newBlock->id);
        return CommandResultMessage(RESULT_CODES::CANNOT_ALLOCATE_BLOCK);
    }

    DataBlock block;
    block.clear();
    block.id = newBlock->id;

    block.write({name.begin(), name.end()}, FILENAME_SIZE, 0);
    block.write(IntParser::writeU64(childId),
                sizeof(uint64_t),
                FILENAME_SIZE);

    filesystem.WriteBlock(block);
    inode.size += ENTRY_SIZE;

    return CommandResultMessage(RESULT_CODES::OK);
}

/**
 * @brief Removes a child entry from a directory.
 *
 * @param filesystem Filesystem reference
 * @param inode Directory inode
 * @param name Entry name to remove
 *
 * @return CommandResultMessage
 */
CommandResultMessage
DirectoryHandler::RemoveChild(Filesystem& filesystem,
                              INode& inode,
                              const std::string& name) {
    if (!inode.isDirectory()) {
        return CommandResultMessage(RESULT_CODES::NOT_A_DIRECTORY);
    }

    constexpr size_t ENTRY_SIZE = FILENAME_SIZE + sizeof(uint64_t);
    auto blocks = inode.GetDataLinks(filesystem);

    for (uint64_t blockId : blocks) {
        DataBlock block = filesystem.ReadBlock(blockId);
        auto data = block.toBytes();

        for (size_t off = 0; off + ENTRY_SIZE <= data.size(); off += ENTRY_SIZE) {
            if (IsEmptySlot(data, off)) continue;

            std::string entryName = DecodeName12(data, off);
            if (entryName != name) continue;

            block.write(std::vector<char>(FILENAME_SIZE, '\0'),
                        FILENAME_SIZE,
                        off);

            block.write(IntParser::writeU64(0),
                        sizeof(uint64_t),
                        off + FILENAME_SIZE);

            filesystem.WriteBlock(block);

            if (inode.size >= ENTRY_SIZE) {
                inode.size -= ENTRY_SIZE;
            }

            return CommandResultMessage(RESULT_CODES::OK);
        }
    }

    return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
}
