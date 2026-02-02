/**
 * @file Filesystem.cpp
 * @brief Core inode-based filesystem implementation.
 *
 * This file implements the main logic of a custom inode-based filesystem.
 * The filesystem is stored inside a single image file and consists of:
 *
 *  - superblock (global metadata)
 *  - inode allocation bitmap
 *  - block allocation bitmap
 *  - inode table
 *  - fixed-size data blocks
 *
 * Responsibilities of this file:
 *  - inode and block allocation / deallocation
 *  - path resolution (absolute & relative)
 *  - directory and file manipulation
 *  - filesystem formatting
 *  - persistence of metadata
 *
 * IMPORTANT DESIGN RULES:
 *  - No user interaction (no std::cin / std::cout)
 *  - No command parsing
 *  - Errors are reported via CommandResultMessage
 *
 * User interaction is handled exclusively by Shell / FilesystemInterface.
 */

#include "../include/Filesystem.h"
#include "../include/DirectoryHandler.h"
#include "../include/FileHandler.h"
#include "../include/INode.h"
#include "../helperStructs/SizeParser.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

// =====================================================
// Helper functions (local to this translation unit)
// =====================================================

/**
 * @brief Converts a filename to a fixed-size on-disk representation.
 *
 * The filesystem uses fixed-length filenames stored directly
 * inside directory data blocks.
 *
 * @param name Input filename
 * @return Fixed-size array if valid, std::nullopt otherwise
 */
std::optional<std::array<char, FILENAME_SIZE>>
NormalizeFilename(const std::string& name) {
    if (name.size() > FILENAME_SIZE) {
        return std::nullopt;
    }

    std::array<char, FILENAME_SIZE> out{};
    // zero-initialized -> unused bytes are '\0'
    std::copy(name.begin(), name.end(), out.begin());
    return out;
}

/**
 * @brief Splits a filesystem path by '/'.
 *
 * Empty segments are ignored.
 *
 * Example:
 *  "/a/b/c" → ["a","b","c"]
 *
 * @param path Input path
 * @return Vector of path components
 */
std::vector<std::string> splitPath(const std::string& path) {
    std::vector<std::string> parts;
    std::string current;

    for (char c : path) {
        if (c == '/') {
            if (!current.empty()) {
                parts.push_back(current);
                current.clear();
            }
        } else {
            current += c;
        }
    }

    if (!current.empty()) {
        parts.push_back(current);
    }

    return parts;
}

// =====================================================
// Inode I/O
// =====================================================

/**
 * @brief Reads an inode from disk.
 *
 * @param nodeId Inode identifier
 * @return Deserialized inode
 */
INode Filesystem::ReadINode(uint64_t nodeId) {
    return INode::fromBytes(
        FileIOHandler->Read(
            superblock.inodeTableOffset + nodeId * INode::BYTE_SIZE,
            INode::BYTE_SIZE
        )
    );
}

/**
 * @brief Writes an inode to disk.
 *
 * @param inode Inode to persist
 */
void Filesystem::WriteINode(INode inode) {
    FileIOHandler->Write(
        superblock.inodeTableOffset + inode.id * INode::BYTE_SIZE,
        inode.toBytes()
    );
}

// =====================================================
// Construction & state
// =====================================================

/**
 * @brief Constructs filesystem bound to an image file.
 *
 * The constructor:
 *  - attempts to open the image
 *  - loads superblock and bitmaps if valid
 *  - sets current working directory to root
 *
 * It does NOT format the filesystem.
 *
 * @param imagePath Path to filesystem image
 */
Filesystem::Filesystem(const std::string& imagePath)
    : imagePath(imagePath),
      FileIOHandler(std::make_unique<FileIO>()),
      formated(false),
      superblock(),
      nodeBmp(0),
      blockBmp(0),
      currentNode() {

    formated = (FileIOHandler->OpenFile(imagePath) == 0);
    if (!formated) {
        return;
    }

    auto raw = FileIOHandler->Read(0, Superblock::BYTE_SIZE);
    if (raw.size() != Superblock::BYTE_SIZE) {
        formated = false;
        return;
    }

    superblock = Superblock::fromBytes(raw);
    if (superblock.magic != magicNumber) {
        formated = false;
        return;
    }

    // Load allocation bitmaps
    nodeBmp = Bitmap::LoadFromBytes(
        FileIOHandler->Read(
            superblock.inodeBitmapOffset,
            superblock.blockBitmapOffset - superblock.inodeBitmapOffset
        )
    );

    blockBmp = Bitmap::LoadFromBytes(
        FileIOHandler->Read(
            superblock.blockBitmapOffset,
            superblock.inodeTableOffset - superblock.blockBitmapOffset
        )
    );

    // Set current directory to root
    currentNode = ReadINode(superblock.rootNodeId);
}

/**
 * @brief Checks whether filesystem is formatted.
 *
 * @return true if filesystem is usable
 */
bool Filesystem::IsFormated() const {
    return formated;
}

// =====================================================
// Path resolution
// =====================================================

/**
 * @brief Resolves a filesystem path to an inode ID.
 *
 * Supports:
 *  - absolute paths
 *  - relative paths
 *  - "." and ".."
 *
 * @param path Filesystem path
 * @return inode ID if exists, std::nullopt otherwise
 */
std::optional<uint64_t>
Filesystem::ResolvePath(const std::string& path) {
    if (path.empty()) {
        return currentNode.id;
    }

    // Start inode depends on absolute/relative path
    INode inode = (path[0] == '/')
        ? ReadINode(superblock.rootNodeId)
        : currentNode;

    for (const auto& part : splitPath(path)) {
        if (part == ".") continue;

        if (part == "..") {
            auto parent = DirectoryHandler::FindChild(*this, inode, "..");
            if (!parent) return std::nullopt;
            inode = ReadINode(*parent);
            continue;
        }

        if (!inode.isDirectory()) return std::nullopt;

        auto next = DirectoryHandler::FindChild(*this, inode, part);
        if (!next) return std::nullopt;

        inode = ReadINode(*next);
    }

    return inode.id;
}

// =====================================================
// File and directory creation
// =====================================================

/**
 * @brief Creates a file or directory.
 *
 * Behavior:
 *  - allocates a new inode
 *  - adds directory entry in parent
 *  - initializes "." and ".." for directories
 *
 * @param path Target path
 * @param type INodeType::File or INodeType::Directory
 * @return Result of the operation
 */
CommandResultMessage
Filesystem::createFile(const std::string& path, INodeType type) {
    if (path.empty() || path == "/") {
        return CommandResultMessage(RESULT_CODES::INVALID_PATH);
    }

    auto parts = splitPath(path);
    std::string name = parts.back();
    parts.pop_back();

    auto nameNorm = NormalizeFilename(name);
    if (!nameNorm) {
        return CommandResultMessage(RESULT_CODES::INVALID_FILENAME);
    }

    std::string parentPath = (path[0] == '/') ? "/" : "";
    for (const auto& p : parts) parentPath += p + "/";

    auto parentId = ResolvePath(parentPath);
    if (!parentId) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    INode parent = ReadINode(*parentId);
    if (!parent.isDirectory()) {
        return CommandResultMessage(RESULT_CODES::NOT_A_DIRECTORY);
    }

    if (DirectoryHandler::FindChild(*this, parent, name)) {
        return CommandResultMessage(RESULT_CODES::FILE_EXISTS);
    }

    auto childOpt = AllocateINode(type, parent.id);
    if (!childOpt) {
        return CommandResultMessage(RESULT_CODES::COULDNT_ALLOCATE_NODE);
    }

    auto res = DirectoryHandler::AddChild(*this, parent, childOpt->id, *nameNorm);
    if (res.Code != RESULT_CODES::OK) {
        FreeNode(childOpt->id);
        return res;
    }

    // Initialize directory entries
    if (type == INodeType::Directory) {
        DirectoryHandler::AddChild(*this, *childOpt, childOpt->id,
                                   *NormalizeFilename("."));
        DirectoryHandler::AddChild(*this, *childOpt, parent.id,
                                   *NormalizeFilename(".."));
    }

    WriteINode(parent);
    WriteINode(*childOpt);
    FileIOHandler->Flush();

    return CommandResultMessage(RESULT_CODES::OK);
}

// =====================================================
// File read / write / remove
// =====================================================

/**
 * @brief Reads contents of a file.
 *
 * Equivalent to UNIX `cat`.
 * Reads all data blocks referenced by the inode
 * and reconstructs file contents.
 *
 * @param path Path to file
 * @return File contents or error
 */
CommandResultMessage Filesystem::readFile(const std::string &path) {
    auto nodeId = ResolvePath(path);
    if (!nodeId) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    INode node = ReadINode(*nodeId);
    if (node.isDirectory()) {
        return CommandResultMessage(RESULT_CODES::IS_A_DIRECTORY);
    }

    auto content = FileHandler::ReadFile(*this, node);
    if (!content) {
        return CommandResultMessage(RESULT_CODES::COULDNT_READ_FILE);
    }

    return CommandResultMessage(RESULT_CODES::OK, *content);
}

/**
 * @brief Writes data to a file (overwrite).
 *
 * Existing file contents are discarded.
 * Allocates and frees blocks as necessary.
 *
 * @param path Target file
 * @param data Data to write
 * @return Result of the operation
 */
CommandResultMessage
Filesystem::writeFile(const std::string &path, const std::string &data) {
    auto nodeId = ResolvePath(path);
    if (!nodeId) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    INode node = ReadINode(*nodeId);
    if (node.isDirectory()) {
        return CommandResultMessage(RESULT_CODES::IS_A_DIRECTORY);
    }

    std::vector<char> input(data.begin(), data.end());

    if (!FileHandler::WriteFile(*this, node, input)) {
        return CommandResultMessage(RESULT_CODES::COULDNT_WRITE_FILE);
    }

    WriteINode(node);
    FileIOHandler->Flush();

    return CommandResultMessage(RESULT_CODES::OK);
}

/**
 * @brief Removes a file or directory.
 *
 * Behavior:
 *  - removes directory entry
 *  - decrements link count
 *  - frees inode and blocks when link count reaches zero
 *
 * Directories must be empty (except "." and "..").
 *
 * @param path Path to remove
 * @return Result of the operation
 */
CommandResultMessage Filesystem::removeFile(const std::string &path) {
    auto parts = splitPath(path);
    if (parts.empty()) {
        return CommandResultMessage(RESULT_CODES::INVALID_PATH);
    }

    std::string name = parts.back();
    parts.pop_back();

    std::string parentPath = (path[0] == '/') ? "/" : "";
    for (const auto &p : parts) {
        parentPath += p + "/";
    }

    auto parentId = ResolvePath(parentPath);
    if (!parentId) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    INode parent = ReadINode(*parentId);

    auto childId = ResolvePath(path);
    if (!childId) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }
    if (*childId == this->currentNode.id) {
        return CommandResultMessage(RESULT_CODES::CANNOT_REMOVE_ACTIVE_DIRECTORY);
    }
    INode child = ReadINode(*childId);

    // Prevent removal of non-empty directory
    if (child.isDirectory() &&
        DirectoryHandler::GetChildren(*this, child).size() > 2) {
        return CommandResultMessage(RESULT_CODES::NOT_EMPTY);
    }


    auto res = DirectoryHandler::RemoveChild(*this, parent, name);
    if (res.Code == RESULT_CODES::OK) {
        child.linkCount--;

        if (child.linkCount == 0) {
            FreeNode(child.id);
        } else {
            WriteINode(child);
        }

        WriteINode(parent);
        FileIOHandler->Flush();
    }

    return res;
}

// =====================================================
// File copy & move
// =====================================================

/**
 * @brief Copies a file.
 *
 * Creates a new inode and duplicates all data blocks.
 * Source file remains unchanged.
 *
 * @param src Source path
 * @param dst Destination path
 * @return Result of the operation
 */
CommandResultMessage
Filesystem::copyFile(const std::string &src, const std::string &dst) {
    auto srcId = ResolvePath(src);
    if (!srcId) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    INode srcNode = ReadINode(*srcId);
    if (!srcNode.isFile()) {
        return CommandResultMessage(RESULT_CODES::IS_A_DIRECTORY);
    }

    auto data = FileHandler::ReadFile(*this, srcNode);
    if (!data) {
        return CommandResultMessage(RESULT_CODES::COULDNT_READ_FILE);
    }

    // Parse destination
    auto parts = splitPath(dst);
    if (parts.empty()) {
        return CommandResultMessage(RESULT_CODES::INVALID_PATH);
    }

    std::string name = parts.back();
    parts.pop_back();

    auto nameNorm = NormalizeFilename(name);
    if (!nameNorm) {
        return CommandResultMessage(RESULT_CODES::INVALID_FILENAME);
    }

    std::string parentPath = (dst[0] == '/') ? "/" : "";
    for (const auto &p : parts) parentPath += p + "/";

    auto parentId = ResolvePath(parentPath);
    if (!parentId) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    INode parent = ReadINode(*parentId);
    if (!parent.isDirectory()) {
        return CommandResultMessage(RESULT_CODES::NOT_A_DIRECTORY);
    }

    if (DirectoryHandler::FindChild(*this, parent, name)) {
        return CommandResultMessage(RESULT_CODES::FILE_EXISTS);
    }

    auto childOpt = AllocateINode(INodeType::File, parent.id);
    if (!childOpt) {
        return CommandResultMessage(RESULT_CODES::COULDNT_ALLOCATE_NODE);
    }

    INode child = *childOpt;

    if (!FileHandler::WriteFile(
            *this, child,
            std::vector<char>(data->begin(), data->end()))) {
        FreeNode(child.id);
        return CommandResultMessage(RESULT_CODES::COULDNT_COPY_FILE);
    }

    auto res = DirectoryHandler::AddChild(*this, parent, child.id, *nameNorm);
    if (res.Code != RESULT_CODES::OK) {
        FreeNode(child.id);
        return res;
    }

    WriteINode(parent);
    WriteINode(child);
    FileIOHandler->Flush();

    return CommandResultMessage(RESULT_CODES::OK);
}

/**
 * @brief Moves or renames a file or directory.
 *
 * Implemented as directory entry manipulation.
 * Data blocks are NOT copied.
 *
 * @param src Source path
 * @param dst Destination path
 * @return Result of the operation
 */
CommandResultMessage
Filesystem::moveFile(const std::string &src, const std::string &dst) {
    auto srcId = ResolvePath(src);
    if (!srcId) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    auto dstExists = ResolvePath(dst);
    if (dstExists) {
        return CommandResultMessage(RESULT_CODES::FILE_EXISTS);
    }

    auto srcParts = splitPath(src);
    auto dstParts = splitPath(dst);

    std::string srcName = srcParts.back();
    std::string dstName = dstParts.back();

    auto srcNameNorm = NormalizeFilename(srcName);
    auto dstNameNorm = NormalizeFilename(dstName);

    if (!srcNameNorm || !dstNameNorm) {
        return CommandResultMessage(RESULT_CODES::INVALID_FILENAME);
    }

    srcParts.pop_back();
    dstParts.pop_back();

    std::string srcParentPath = (src[0] == '/') ? "/" : "";
    for (const auto &p : srcParts) srcParentPath += p + "/";

    std::string dstParentPath = (dst[0] == '/') ? "/" : "";
    for (const auto &p : dstParts) dstParentPath += p + "/";

    auto srcParentId = ResolvePath(srcParentPath);
    auto dstParentId = ResolvePath(dstParentPath);

    if (!srcParentId || !dstParentId) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    INode srcParent = ReadINode(*srcParentId);
    INode dstParent = ReadINode(*dstParentId);

    auto srcNode = ReadINode(*srcId);

    auto res = DirectoryHandler::RemoveChild(*this, srcParent, srcName);
    if (res.Code != RESULT_CODES::OK) {
        return res;
    }

    res = DirectoryHandler::AddChild(*this, dstParent, srcNode.id, *dstNameNorm);
    if (res.Code != RESULT_CODES::OK) {
        // rollback
        DirectoryHandler::AddChild(*this, srcParent, srcNode.id, *srcNameNorm);
        return CommandResultMessage(RESULT_CODES::COULDNT_MOVE_FILE);
    }

    // Update ".." if directory moved
    if (srcNode.isDirectory()) {
        DirectoryHandler::RemoveChild(*this, srcNode, "..");
        DirectoryHandler::AddChild(*this, srcNode, dstParent.id,
                                   *NormalizeFilename(".."));
        WriteINode(srcNode);
    }

    WriteINode(srcParent);
    WriteINode(dstParent);
    FileIOHandler->Flush();

    return CommandResultMessage(RESULT_CODES::OK);
}

// =====================================================
// Directory operations
// =====================================================

/**
 * @brief Lists directory contents.
 *
 * Equivalent to UNIX `ls`.
 *
 * @param path Directory path
 * @return Listing or error
 */
CommandResultMessage Filesystem::listDirectory(const std::string &path) {
    INode node = path.empty()
        ? currentNode
        : ReadINode(*ResolvePath(path));

    if (!node.isDirectory()) {
        return CommandResultMessage(RESULT_CODES::NOT_A_DIRECTORY);
    }

    auto children = DirectoryHandler::GetChildren(*this, node);

    std::string out;
    for (const auto &entry : children) {
        auto tmp = ReadINode(entry.second);
        out += (tmp.isFile() ? "FILE: " : "DIR: ") + entry.first + "\n";
    }

    return CommandResultMessage(RESULT_CODES::OK, out);
}

/**
 * @brief Changes current working directory.
 *
 * @param path Target directory
 * @return Result of the operation
 */
CommandResultMessage Filesystem::changeDirectory(const std::string &path) {
    auto id = ResolvePath(path);
    if (!id) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    auto node = ReadINode(*id);
    if (!node.isDirectory()) {
        return CommandResultMessage(RESULT_CODES::NOT_A_DIRECTORY);
    }

    currentNode = node;
    return CommandResultMessage(RESULT_CODES::OK);
}

/**
 * @brief Prints current working directory.
 *
 * Equivalent to UNIX `pwd`.
 *
 * @return Absolute path of current directory
 */
CommandResultMessage Filesystem::printWorkingDirectory() {
    INode temp = currentNode;
    std::vector<std::string> parts;

    while (temp.id != superblock.rootNodeId) {
        auto parentId = DirectoryHandler::FindChild(*this, temp, "..");
        INode parent = ReadINode(*parentId);

        for (const auto &child : DirectoryHandler::GetChildren(*this, parent)) {
            if (child.second == temp.id) {
                parts.push_back(child.first);
                break;
            }
        }
        temp = parent;
    }

    std::reverse(parts.begin(), parts.end());

    std::string path;
    for (const auto &p : parts) path += "/" + p;
    if (path.empty()) path = "/";

    return CommandResultMessage(RESULT_CODES::OK, path);
}

// =====================================================
// Metadata & statistics
// =====================================================

/**
 * @brief Returns metadata for file or directory.
 *
 * Similar to UNIX `stat`.
 *
 * @param path Target path
 * @return Metadata description
 */
CommandResultMessage Filesystem::getInfo(const std::string &path) {
    auto id = ResolvePath(path);
    if (!id) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    INode node = ReadINode(*id);

    std::stringstream out;
    out << "INode: " << node.id << "\n";
    out << "Type: " << (node.isFile() ? "File" : "Directory") << "\n";
    out << "Size: " << node.size << " bytes\n";
    out << "Links: " << node.linkCount << "\n";
    out << "Blocks: ";

    for (auto b : node.GetBlocks(*this)) out << b << " ";
    out << "\n";

    return CommandResultMessage(RESULT_CODES::OK, out.str());
}

/**
 * @brief Returns filesystem statistics.
 *
 * @return Global filesystem info
 */
CommandResultMessage Filesystem::statFS() const {
    std::stringstream out;

    out << "Filesystem size: " << superblock.size << "\n";
    out << "Total inodes: " << superblock.totalInodes << "\n";
    out << "Free inodes: " << superblock.freeInodes << "\n";
    out << "Total blocks: " << superblock.totalBlocks << "\n";
    out << "Free blocks: " << superblock.freeBlocks << "\n";

    return CommandResultMessage(RESULT_CODES::OK, out.str());
}

// =====================================================
// Block I/O
// =====================================================

/**
 * @brief Reads a data block from disk.
 *
 * Performs bounds checking and reads exactly one block
 * of size superblock.blockSize.
 *
 * @param blockId Block identifier
 * @return DataBlock instance
 *
 * @throws std::runtime_error on invalid read
 */
DataBlock Filesystem::ReadBlock(uint64_t blockId) {
    if (blockId >= superblock.totalBlocks) {
        throw std::runtime_error("Invalid block ID");
    }

    auto raw = FileIOHandler->Read(
        superblock.dataBlocksOffset + blockId * superblock.blockSize,
        superblock.blockSize
    );

    if (raw.size() != superblock.blockSize) {
        throw std::runtime_error("Short block read");
    }

    DataBlock block = DataBlock::fromBytes(raw, blockId);
    block.id = blockId; // critical: restore ID
    return block;
}

/**
 * @brief Writes a data block to disk.
 *
 * @param block DataBlock to persist
 */
void Filesystem::WriteBlock(DataBlock block) {
    FileIOHandler->Write(
        superblock.dataBlocksOffset + block.id * superblock.blockSize,
        block.toBytes()
    );
}

// =====================================================
// Allocation
// =====================================================

/**
 * @brief Allocates a new inode.
 *
 * Updates inode bitmap and initializes inode structure.
 * Directories get one data block automatically.
 *
 * @param type Inode type
 * @param parentNodeId Parent directory inode ID
 * @return Allocated inode or nullopt
 */
std::optional<INode>
Filesystem::AllocateINode(INodeType type, uint64_t parentNodeId) {
    auto freeIndex = nodeBmp.FindFirstFree();
    if (!freeIndex) {
        return std::nullopt;
    }

    nodeBmp.Set(*freeIndex, true);
    superblock.freeInodes--;

    INode node(*freeIndex, type);

    // Directories must have at least one block
    if (type == INodeType::Directory) {
        auto block = AllocateBlock();
        if (!block || !node.AttachBlock(block->id, *this)) {
            FreeNode(node.id);
            return std::nullopt;
        }
    }

    WriteINode(node);
    return node;
}

/**
 * @brief Frees an inode and all its blocks.
 *
 * @param nodeId Inode ID
 */
void Filesystem::FreeNode(uint64_t nodeId) {
    INode node = ReadINode(nodeId);

    // Free all blocks (direct + indirect)
    for (auto block : node.GetBlocks(*this)) {
        FreeBlock(block);
    }

    nodeBmp.Set(nodeId, false);
    superblock.freeInodes++;
}

/**
 * @brief Allocates a new data block.
 *
 * @return Allocated block or nullopt
 */
std::optional<DataBlock> Filesystem::AllocateBlock() {
    auto freeBlock = blockBmp.FindFirstFree();
    if (!freeBlock) {
        return std::nullopt;
    }

    blockBmp.Set(*freeBlock, true);
    superblock.freeBlocks--;

    DataBlock block;
    block.id = *freeBlock;
    WriteBlock(block);

    return block;
}

/**
 * @brief Frees a data block.
 *
 * @param blockId Block ID
 */
void Filesystem::FreeBlock(uint64_t blockId) {
    blockBmp.Set(blockId, false);
    superblock.freeBlocks++;
}

// =====================================================
// Persistence
// =====================================================

/**
 * @brief Flushes all filesystem metadata to disk.
 *
 * Writes:
 *  - superblock
 *  - inode bitmap
 *  - block bitmap
 */
void Filesystem::Flush() {
    FileIOHandler->Write(0, superblock.toBytes());
    FileIOHandler->Write(
        superblock.inodeBitmapOffset,
        nodeBmp.SaveToBytes()
    );
    FileIOHandler->Write(
        superblock.blockBitmapOffset,
        blockBmp.SaveToBytes()
    );

    FileIOHandler->Flush();
}

// =====================================================
// Filesystem formatting
// =====================================================

/**
 * @brief Formats filesystem image.
 *
 * WARNING:
 *  - destroys all existing data
 *  - recreates filesystem layout
 *
 * @param size Filesystem size string (e.g. "64MB")
 * @return Result of the operation
 */
CommandResultMessage Filesystem::format(const std::string& size) {
    uint64_t totalBytes;
    if (!ParseSize(size, totalBytes)) {
        return CommandResultMessage(RESULT_CODES::INVALID_SIZE);
    }

    // Recreate image
    FileIOHandler->Close();
    if (!FileIOHandler->Create(imagePath, totalBytes)) {
        return CommandResultMessage(RESULT_CODES::CANNOT_CREATE_IMAGE);
    }

    FileIOHandler->Empty();

    constexpr uint32_t BLOCK_SIZE = DataBlock::BLOCK_SIZE;
    constexpr uint32_t BLOCKS_PER_INODE = 4;

    uint64_t blocks = totalBytes / BLOCK_SIZE;
    uint64_t inodes = 0;

    // Fit metadata + blocks into image
    while (blocks > 0) {
        inodes = blocks / BLOCKS_PER_INODE;

        uint64_t metadata =
            Superblock::BYTE_SIZE +
            ((inodes + 7) / 8) +
            ((blocks + 7) / 8) +
            inodes * INode::BYTE_SIZE;

        if (metadata + blocks * BLOCK_SIZE <= totalBytes) {
            break;
        }
        blocks--;
    }

    if (blocks == 0 || inodes == 0) {
        return CommandResultMessage(RESULT_CODES::INVALID_SIZE);
    }

    // Initialize superblock
    superblock = {};
    superblock.magic = magicNumber;
    superblock.blockSize = BLOCK_SIZE;
    superblock.totalBlocks = blocks;
    superblock.totalInodes = inodes;
    superblock.size = totalBytes;
    superblock.freeBlocks = blocks;
    superblock.freeInodes = inodes;

    superblock.inodeBitmapOffset = Superblock::BYTE_SIZE;
    superblock.blockBitmapOffset =
        superblock.inodeBitmapOffset + ((inodes + 7) / 8);
    superblock.inodeTableOffset =
        superblock.blockBitmapOffset + ((blocks + 7) / 8);
    superblock.dataBlocksOffset =
        superblock.inodeTableOffset + inodes * INode::BYTE_SIZE;

    superblock.rootNodeId = 0;

    // Initialize bitmaps
    nodeBmp = Bitmap(inodes);
    blockBmp = Bitmap(blocks);

    // Create root directory
    auto root = AllocateINode(INodeType::Directory, 0);
    if (!root || root->id != 0) {
        return CommandResultMessage(RESULT_CODES::COULDNT_ALLOCATE_NODE);
    }

    currentNode = *root;

    DirectoryHandler::AddChild(
        *this, currentNode, currentNode.id,
        *NormalizeFilename(".")
    );
    DirectoryHandler::AddChild(
        *this, currentNode, currentNode.id,
        *NormalizeFilename("..")
    );

    formated = true;
    Flush();

    return CommandResultMessage(RESULT_CODES::OK);
}

// =====================================================
// Hard link support
// =====================================================

/**
 * @brief Creates a hard link.
 *
 * Adds a new directory entry pointing to an existing inode.
 *
 * @param file Existing file path
 * @param newPath New link path
 * @return Result of operation
 */
CommandResultMessage
Filesystem::link(const std::string& file, const std::string& newPath) {
    auto srcId = ResolvePath(file);
    if (!srcId) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    INode src = ReadINode(*srcId);
    if (!src.isFile()) {
        return CommandResultMessage(RESULT_CODES::IS_A_DIRECTORY);
    }

    auto parts = splitPath(newPath);
    if (parts.empty()) {
        return CommandResultMessage(RESULT_CODES::INVALID_PATH);
    }

    std::string name = parts.back();
    auto nameNorm = NormalizeFilename(name);
    if (!nameNorm) {
        return CommandResultMessage(RESULT_CODES::INVALID_FILENAME);
    }

    parts.pop_back();

    std::string parentPath = (newPath[0] == '/') ? "/" : "";
    for (const auto& p : parts) parentPath += p + "/";

    auto parentId = ResolvePath(parentPath);
    if (!parentId) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    INode parent = ReadINode(*parentId);
    if (!parent.isDirectory()) {
        return CommandResultMessage(RESULT_CODES::NOT_A_DIRECTORY);
    }

    if (DirectoryHandler::FindChild(*this, parent, name)) {
        return CommandResultMessage(RESULT_CODES::FILE_EXISTS);
    }

    auto res = DirectoryHandler::AddChild(*this, parent, src.id, *nameNorm);
    if (res.Code != RESULT_CODES::OK) {
        return res;
    }

    src.linkCount++;
    WriteINode(parent);
    WriteINode(src);
    Flush();

    return CommandResultMessage(RESULT_CODES::OK);
}
