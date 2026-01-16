#include "../include/FilesystemInterface.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

// =====================================================
// Construction / destruction
// =====================================================

/**
 * @brief Constructs a filesystem interface bound to an image path.
 *
 * Initializes the Filesystem instance and registers all commands.
 */
FilesystemInterface::FilesystemInterface(std::string path) {
    imagePath = std::move(path);
    filesystem = std::make_unique<Filesystem>(imagePath);
    RegisterCommands();
}

/**
 * @brief Destructor.
 *
 * Ensures filesystem metadata is flushed to disk.
 */
FilesystemInterface::~FilesystemInterface() {
    filesystem->Flush();
}

// =====================================================
// Command execution
// =====================================================

/**
 * @brief Executes a shell command.
 *
 * Handles:
 *  - command parsing
 *  - dispatch
 *  - global filesystem state validation
 *  - centralized flush
 */
CommandResultMessage
FilesystemInterface::Execute(const std::string& command) {
    auto commandName = ParseCommand(command);

    // Only a limited set of commands is allowed before formatting
    if (!filesystem->IsFormated() &&
        commandName != "format" &&
        commandName != "load" &&
        commandName != "exit") {
        return CommandResultMessage(RESULT_CODES::FILESYSTEM_NOT_FORMATED);
    }

    auto it = commandMap.find(commandName);
    if (it == commandMap.end()) {
        return CommandResultMessage(RESULT_CODES::INVALID_COMMAND);
    }

    auto args = ParseParams(command);
    auto msg = it->second(args);

    // Centralized persistence point
    filesystem->Flush();
    return msg;
}

// =====================================================
// Parsing helpers
// =====================================================

/**
 * @brief Extracts command name from input.
 */
std::string
FilesystemInterface::ParseCommand(const std::string& command) {
    std::istringstream iss(command);
    std::string out;
    iss >> out;
    return out;
}

/**
 * @brief Parses command parameters (space-separated).
 */
std::vector<std::string>
FilesystemInterface::ParseParams(const std::string& input) {
    std::istringstream iss(input);
    std::vector<std::string> params;
    std::string token;

    // Skip command name
    iss >> token;

    while (iss >> token) {
        params.push_back(token);
    }
    return params;
}

// =====================================================
// Command handlers
// =====================================================

CommandResultMessage
FilesystemInterface::cmd_cp(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    return filesystem->copyFile(args[0], args[1]);
}

CommandResultMessage
FilesystemInterface::cmd_mv(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    return filesystem->moveFile(args[0], args[1]);
}

CommandResultMessage
FilesystemInterface::cmd_rm(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    return filesystem->removeFile(args[0]);
}

CommandResultMessage
FilesystemInterface::cmd_mkdir(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    return filesystem->createFile(args[0], INodeType::Directory);
}

CommandResultMessage
FilesystemInterface::cmd_rmdir(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    return filesystem->removeFile(args[0]);
}

CommandResultMessage
FilesystemInterface::cmd_ls(const std::vector<std::string>& args) {
    if (args.size() > 1) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    return filesystem->listDirectory(args.empty() ? "" : args[0]);
}

CommandResultMessage
FilesystemInterface::cmd_cat(const std::vector<std::string>& args) {
    if (args.size() > 1) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    return filesystem->readFile(args.empty() ? "" : args[0]);
}

CommandResultMessage
FilesystemInterface::cmd_cd(const std::vector<std::string>& args) {
    if (args.size() > 1) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    return filesystem->changeDirectory(args.empty() ? "." : args[0]);
}

CommandResultMessage
FilesystemInterface::cmd_pwd(const std::vector<std::string>& args) {
    if (!args.empty()) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    return filesystem->printWorkingDirectory();
}

CommandResultMessage
FilesystemInterface::cmd_info(const std::vector<std::string>& args) {
    if (args.size() > 1) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    return filesystem->getInfo(args.empty() ? "" : args[0]);
}

CommandResultMessage
FilesystemInterface::cmd_statfs(const std::vector<std::string>& args) {
    if (!args.empty()) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    return filesystem->statFS();
}

// =====================================================
// Import / export
// =====================================================

CommandResultMessage
FilesystemInterface::cmd_incp(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }

    std::ifstream file(args[0], std::ios::binary);
    if (!file.is_open()) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    auto create = filesystem->createFile(args[1], INodeType::File);
    if (create.Code != RESULT_CODES::OK) {
        return create;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    auto write = filesystem->writeFile(args[1], buffer.str());
    if (write.Code != RESULT_CODES::OK) {
        filesystem->removeFile(args[1]);
    }

    return write;
}

CommandResultMessage
FilesystemInterface::cmd_outcp(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }

    std::ofstream file(
        args[1],
        std::ios::out | std::ios::binary | std::ios::trunc
    );
    if (!file.is_open()) {
        return CommandResultMessage(RESULT_CODES::COULDNT_WRITE_FILE);
    }

    auto read = filesystem->readFile(args[0]);
    if (read.Code != RESULT_CODES::OK) {
        return read;
    }

    file << read.Msg;
    file.flush();

    return CommandResultMessage(RESULT_CODES::OK);
}

// =====================================================
// Script loading
// =====================================================

/**
 * @brief Splits input by newline (handles Windows CRLF).
 */
static std::vector<std::string>
SplitByNewline(const std::string& input) {
    std::vector<std::string> lines;
    std::istringstream iss(input);
    std::string line;

    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(line);
    }
    return lines;
}

CommandResultMessage
FilesystemInterface::cmd_load(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }

    if (!std::filesystem::exists(args[0])) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    std::ifstream file(args[0]);
    if (!file.is_open()) {
        return CommandResultMessage(RESULT_CODES::PATH_NOT_FOUND);
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    for (const auto& cmd : SplitByNewline(buffer.str())) {
        auto msg = Execute(cmd);
        if (msg.Code != RESULT_CODES::OK) {
            return msg;
        }
    }
    return CommandResultMessage(RESULT_CODES::OK);
}

// =====================================================
// System commands
// =====================================================

CommandResultMessage
FilesystemInterface::cmd_format(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    return filesystem->format(args[0]);
}

CommandResultMessage
FilesystemInterface::cmd_exit(const std::vector<std::string>& args) {
    if (!args.empty()) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    filesystem->Flush();
    return CommandResultMessage(RESULT_CODES::EXIT);
}

CommandResultMessage
FilesystemInterface::cmd_ln(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        return CommandResultMessage(RESULT_CODES::INVALID_PARAMETERS);
    }
    return filesystem->link(args[0], args[1]);
}
