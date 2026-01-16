#include "../include/INode.h"
#include "../include/Filesystem.h"
#include "../helperStructs/IntParser.h"

#include <cstdint>
#include <vector>

// =====================================================
// Constructors
// =====================================================

/**
 * @brief Default constructor.
 *
 * Used primarily during deserialization.
 */
INode::INode()
    : id(0),
      type(INodeType::File),
      size(0),
      linkCount(0),
      indirectBlock(NO_BLOCK),
      indirectBlock2(NO_BLOCK) {
    directBlocks.fill(NO_BLOCK);
}

/**
 * @brief Constructs a newly allocated inode.
 *
 * @param nodeId Inode identifier
 * @param type Inode type (file or directory)
 */
INode::INode(uint64_t nodeId, INodeType type)
    : id(nodeId),
      type(type),
      size(0),
      linkCount(1),
      indirectBlock(NO_BLOCK),
      indirectBlock2(NO_BLOCK) {
    directBlocks.fill(NO_BLOCK);
}

// =====================================================
// Type helpers
// =====================================================

bool INode::isFile() const {
    return type == INodeType::File;
}

bool INode::isDirectory() const {
    return type == INodeType::Directory;
}

// =====================================================
// Block helpers
// =====================================================

/**
 * @brief Clears all block references.
 *
 * Does NOT free blocks in bitmap.
 */
void INode::clearBlocks() {
    directBlocks.fill(NO_BLOCK);
    indirectBlock = NO_BLOCK;
    indirectBlock2 = NO_BLOCK;
}

// =====================================================
// Serialization
// =====================================================

/**
 * @brief Serializes inode into raw bytes.
 *
 * Fixed layout, independent of compiler padding.
 */
std::vector<char> INode::toBytes() const {
    std::vector<char> out;

    auto push = [&](uint64_t v) {
        auto bytes = IntParser::writeU64(v);
        out.insert(out.end(), bytes.begin(), bytes.end());
    };

    push(id);
    push(static_cast<uint64_t>(type));
    push(size);
    push(linkCount);

    for (auto block : directBlocks) {
        push(block);
    }

    push(indirectBlock);
    push(indirectBlock2);

    return out;
}

/**
 * @brief Deserializes inode from raw bytes.
 */
INode INode::fromBytes(std::vector<char> data) {
    std::vector<uint64_t> fields;
    fields.reserve(data.size() / 8);

    for (size_t i = 0; i + 8 <= data.size(); i += 8) {
        fields.push_back(
            IntParser::readU64(
                std::vector<char>(data.begin() + i, data.begin() + i + 8)
            )
        );
    }

    INode node;
    size_t idx = 0;

    node.id = fields[idx++];
    node.type = static_cast<INodeType>(fields[idx++]);
    node.size = fields[idx++];
    node.linkCount = fields[idx++];

    for (size_t i = 0; i < DIRECT_BLOCKS; ++i) {
        node.directBlocks[i] = fields[idx++];
    }

    node.indirectBlock = fields[idx++];
    node.indirectBlock2 = fields[idx++];

    return node;
}

// =====================================================
// Block traversal
// =====================================================

/**
 * @brief Returns ONLY data blocks referenced by this inode.
 *
 * Skips metadata blocks (indirect tables).
 */
std::vector<uint64_t>
INode::GetDataLinks(Filesystem& filesystem) {
    std::vector<uint64_t> out;

    // Direct blocks
    for (auto block : directBlocks) {
        if (block != NO_BLOCK) {
            out.push_back(block);
        }
    }

    // Single indirect
    if (indirectBlock != NO_BLOCK) {
        auto data = filesystem.ReadBlock(indirectBlock).toBytes();

        for (size_t i = 0; i + 8 <= data.size(); i += 8) {
            uint64_t b = IntParser::readU64(
                std::vector<char>(data.begin() + i, data.begin() + i + 8)
            );
            if (b != NO_BLOCK) {
                out.push_back(b);
            }
        }
    }

    // Double indirect
    if (indirectBlock2 != NO_BLOCK) {
        auto first = filesystem.ReadBlock(indirectBlock2).toBytes();

        for (size_t i = 0; i + 8 <= first.size(); i += 8) {
            uint64_t tableId = IntParser::readU64(
                std::vector<char>(first.begin() + i, first.begin() + i + 8)
            );
            if (tableId == NO_BLOCK) continue;

            auto second = filesystem.ReadBlock(tableId).toBytes();
            for (size_t j = 0; j + 8 <= second.size(); j += 8) {
                uint64_t b = IntParser::readU64(
                    std::vector<char>(second.begin() + j, second.begin() + j + 8)
                );
                if (b != NO_BLOCK) {
                    out.push_back(b);
                }
            }
        }
    }

    return out;
}

/**
 * @brief Returns ALL blocks used by inode, including metadata.
 */
std::vector<uint64_t>
INode::GetBlocks(Filesystem& filesystem) {
    std::vector<uint64_t> out;

    for (auto block : directBlocks) {
        if (block != NO_BLOCK) {
            out.push_back(block);
        }
    }

    if (indirectBlock != NO_BLOCK) {
        out.push_back(indirectBlock);

        auto data = filesystem.ReadBlock(indirectBlock).toBytes();
        for (size_t i = 0; i + 8 <= data.size(); i += 8) {
            uint64_t b = IntParser::readU64(
                std::vector<char>(data.begin() + i, data.begin() + i + 8)
            );
            if (b != NO_BLOCK) {
                out.push_back(b);
            }
        }
    }

    if (indirectBlock2 != NO_BLOCK) {
        out.push_back(indirectBlock2);

        auto first = filesystem.ReadBlock(indirectBlock2).toBytes();
        for (size_t i = 0; i + 8 <= first.size(); i += 8) {
            uint64_t tableId = IntParser::readU64(
                std::vector<char>(first.begin() + i, first.begin() + i + 8)
            );
            if (tableId == NO_BLOCK) continue;

            out.push_back(tableId);

            auto second = filesystem.ReadBlock(tableId).toBytes();
            for (size_t j = 0; j + 8 <= second.size(); j += 8) {
                uint64_t b = IntParser::readU64(
                    std::vector<char>(second.begin() + j, second.begin() + j + 8)
                );
                if (b != NO_BLOCK) {
                    out.push_back(b);
                }
            }
        }
    }

    return out;
}

// =====================================================
// Block attachment
// =====================================================

/**
 * @brief Attaches a data block to this inode.
 *
 * Automatically allocates indirect blocks if needed.
 */
bool INode::AttachBlock(uint64_t blockId, Filesystem& filesystem) {
    // Direct blocks
    for (auto& block : directBlocks) {
        if (block == NO_BLOCK) {
            block = blockId;
            return true;
        }
    }

    // Single indirect
    if (indirectBlock == NO_BLOCK) {
        auto indirect = filesystem.AllocateBlock();
        if (!indirect) return false;

        indirectBlock = indirect->id;
        DataBlock zero;
        zero.clear();
        zero.id = indirectBlock;
        filesystem.WriteBlock(zero);
    }

    {
        DataBlock indirect = filesystem.ReadBlock(indirectBlock);
        auto data = indirect.toBytes();

        for (size_t i = 0; i + 8 <= data.size(); i += 8) {
            uint64_t tmp = IntParser::readU64(
                std::vector<char>(data.begin() + i, data.begin() + i + 8)
            );
            if (tmp == NO_BLOCK) {
                indirect.write(
                    IntParser::writeU64(blockId),
                    8,
                    i
                );
                filesystem.WriteBlock(indirect);
                return true;
            }
        }
    }

    // Double indirect
    if (indirectBlock2 == NO_BLOCK) {
        auto indirect2 = filesystem.AllocateBlock();
        if (!indirect2) return false;

        indirectBlock2 = indirect2->id;
        DataBlock zero;
        zero.clear();
        zero.id = indirectBlock2;
        filesystem.WriteBlock(zero);
    }

    DataBlock first = filesystem.ReadBlock(indirectBlock2);
    auto firstData = first.toBytes();

    for (size_t i = 0; i + 8 <= firstData.size(); i += 8) {
        uint64_t tableId = IntParser::readU64(
            std::vector<char>(firstData.begin() + i, firstData.begin() + i + 8)
        );

        if (tableId == NO_BLOCK) {
            auto table = filesystem.AllocateBlock();
            if (!table) return false;

            tableId = table->id;
            first.write(IntParser::writeU64(tableId), 8, i);
            filesystem.WriteBlock(first);

            DataBlock zero;
            zero.clear();
            zero.id = tableId;
            filesystem.WriteBlock(zero);
        }

        DataBlock second = filesystem.ReadBlock(tableId);
        auto secondData = second.toBytes();

        for (size_t j = 0; j + 8 <= secondData.size(); j += 8) {
            uint64_t tmp = IntParser::readU64(
                std::vector<char>(secondData.begin() + j, secondData.begin() + j + 8)
            );
            if (tmp == NO_BLOCK) {
                second.write(IntParser::writeU64(blockId), 8, j);
                filesystem.WriteBlock(second);
                return true;
            }
        }
    }

    return false;
}
